#include <Arduino.h>
#include <ctype.h>
#include <math.h>
#include <string.h>

#include "blackbox_config.h"
#include "sensor_manager.h"
#include "ai_inference.h"
#include "ai_confidence.h"
#include "ai_trend.h"
#include "ai_watchdog.h"
#include "ai_fusion.h"
#include "blackbox_manager.h"
#include "assistant_engine.h"
#include "nano_lm_engine.h"
#include "ai_engines.h"
#include "ble_manager.h"

// ============================================================================
// RUNTIME STATE
// ============================================================================
namespace {

constexpr uint8_t kMaxSerialBytesPerPoll = 64U;

bool g_sensors_init_ok  = false;
bool g_ai_ready         = false;
bool g_ble_ready        = false;

// AI diagnostic flags
bool g_ai_diag_continuous = false;
bool g_ai_diag_one_shot   = false;

// Scheduling timestamps
uint32_t g_last_cycle_ms      = 0;
uint32_t g_last_status_ms     = 0;
uint32_t g_last_led_ms        = 0;
uint32_t g_last_trend_ms      = 0;
uint32_t g_last_processed_seq = 0;
bool     g_led_state          = false;

// Fixed-size non-blocking serial command buffer
char   g_serial_buf[ASSISTANT_MAX_QUESTION_LEN + 1];
size_t g_serial_len        = 0;
bool   g_serial_overflowed = false;

// ============================================================================
// HELPERS
// ============================================================================

AiInferenceResult makeSkippedAiResult(AiClassification cls, uint32_t now_ms) {
    AiInferenceResult res;
    memset(&res, 0, sizeof(res));
    res.classification        = cls;
    res.alert_state           = AI_ALERT_NONE;
    res.grade                 = GRADE_NORMAL;
    res.trend                 = TREND_STABLE;
    res.valid                 = false;
    res.mse                   = NAN;
    res.threshold             = aiInferenceGetModelInfo().threshold;
    res.confidence            = 0.0f;
    res.severity_score        = 0.0f;
    res.mse_ratio             = 0.0f;
    res.timestamp_ms          = now_ms;
    res.primary_error_feature   = 255;
    res.secondary_error_feature = 255;
    return res;
}

void printBootSummary() {
    const SensorSnapshot& snap = sensorManagerGetSnapshot();
    const AiModelInfo& model   = aiInferenceGetModelInfo();
    const BlackBoxState& st    = blackboxGetState();

    BB_LOGLN("\n===================================================================");
    BB_LOGLN("   AUTONOMOUS BLACK-BOX & CRASH INVESTIGATOR v2  (ESP32-WROOM-32)");
    BB_LOGLN("===================================================================");
    BB_LOGF("Chip: %s rev %d | CPU: %lu MHz | Flash: %lu KB | Heap: %lu B\n",
            ESP.getChipModel(),
            ESP.getChipRevision(),
            static_cast<unsigned long>(ESP.getCpuFreqMHz()),
            static_cast<unsigned long>(ESP.getFlashChipSize() / 1024UL),
            static_cast<unsigned long>(ESP.getFreeHeap()));
    BB_LOGF("Boot #%lu | NVS: %s | Threshold: %.6f (%s)\n",
            static_cast<unsigned long>(st.boot_count_nvs),
            st.persistent_storage_enabled ? "OK" : "unavailable",
            st.frozen_threshold,
            st.threshold_from_nvs ? "NVS-calibrated" : "default");
    BB_LOGF("Sensors: %s | Mode: %s | MAX6675=%s MPU6050=%s INA219=%s\n",
            g_sensors_init_ok ? "ALL_OK" : "PARTIAL/FAULT",
            snap.simulated_mode ? "SIMULATED" : "REAL_HW",
            snap.max6675_ready ? "OK" : sensorErrorToString(snap.temp_err),
            snap.mpu6050_ready ? "OK" : sensorErrorToString(snap.vib_err),
            snap.ina219_ready  ? "OK" : sensorErrorToString(snap.volt_err));
    BB_LOGF("AI X-AI: %s | Dual-INT8 Weights=%lu B | Ops=%u | Scratch=%u B | Thr=%.6f\n",
            model.initialized ? "READY" : aiInitErrorToString(model.init_error),
            static_cast<unsigned long>(model.total_model_size_bytes),
            static_cast<unsigned int>(model.inspected_op_count),
            static_cast<unsigned int>(model.arena_used_bytes),
            model.threshold);
    BB_LOGF("NanoLM: READY | RAG=%lu KB (%u cards) + NanoGPT-MQA=%lu KB (501K INT8) | SRAM=%lu KB\n",
            static_cast<unsigned long>(nanoLmGetRagFlashBytes() / 1024UL),
            static_cast<unsigned int>(nanoLmGetRagCardCount()),
            static_cast<unsigned long>(nanoLmGetGptFlashBytes() / 1024UL),
            static_cast<unsigned long>(nanoLmGetSramBytes() / 1024UL));
    BB_LOGF("Storage: Sketch=%lu B used | FreeSlot=%lu B | Heap=%lu B\n",
            static_cast<unsigned long>(ESP.getSketchSize()),
            static_cast<unsigned long>(ESP.getFreeSketchSpace()),
            static_cast<unsigned long>(ESP.getFreeHeap()));
    BB_LOGF("BLE: %s | Name: %s\n",
            g_ble_ready ? "READY" : "FAILED",
            BLE_DEVICE_NAME);
    BB_LOGLN("Serial commands:");
    BB_LOGLN("  sim normal/anomaly/electrical/all/fault_temp/fault_vib/drift");
    BB_LOGLN("  sim overheat | sim battery_low | sim overcurrent");
    BB_LOGLN("  ai trace | ai diag on/off | ai selftest | ai benchmark | memory | events | ble | trend | fusion");
    BB_LOGLN("  calibrate start | calibrate abort | calibrate status");
    BB_LOGLN("  gpt <prompt> | rag <query> | what can you do | Or ask any general/car question!");
    BB_LOGLN("===================================================================\n");
}

void printRecentEventsToSerial() {
    const BlackBoxState& st = blackboxGetState();
    const uint8_t count     = blackboxGetEventCount();
    BB_LOGF("[EVENTS] %u/%u events in RAM (overwritten=%lu, boot #%lu)\n",
            static_cast<unsigned int>(count),
            static_cast<unsigned int>(blackboxGetEventCapacity()),
            static_cast<unsigned long>(st.overflow_overwrite_count),
            static_cast<unsigned long>(st.boot_count_nvs));
    for (uint8_t i = 0; i < count; ++i) {
        BlackBoxEvent evt;
        if (blackboxGetRecentEvent(i, &evt)) {
            char up_str[24];
            blackboxFormatUptime(evt.uptime_ms, up_str, sizeof(up_str));
            BB_LOGF("  #%lu [%s|%s] @ %s | AI=%s | Grade=%s | Score=%.1f | MSE=%s | flags=0x%02X\n",
                    static_cast<unsigned long>(evt.seq_id),
                    blackboxSeverityToString(evt.severity),
                    blackboxEventTypeToString(evt.type),
                    up_str,
                    aiClassificationToString(evt.ai_class),
                    aiGradeToString(evt.grade),
                    evt.severity_score,
                    isnan(evt.mse) ? "N/A" : "",
                    evt.sensor_valid_flags);
            if (!isnan(evt.mse)) {
                BB_LOGF("    MSE=%.6f (%.2fx) Primary=%s Secondary=%s\n",
                        evt.mse, evt.mse_ratio,
                        aiFeatureIndexToName(evt.primary_error_feature),
                        aiFeatureIndexToName(evt.secondary_error_feature));
            }
        }
    }
}

void printTrendReport() {
    const TrendReport& t = aiTrendGetLastReport();
    BB_LOGF("[TREND] Dir=%s | Slope=%.5f/step | Var=%.6f | Min=%.6f Max=%.6f Mean=%.6f\n",
            aiTrendToString(t.direction),
            t.mse_slope, t.mse_variance, t.mse_min, t.mse_max, t.mse_mean);
    BB_LOGF("[TREND] ROC spike=%s (last=%.5f) | Intermittent=%s | AnomalyFraction=%u/%u\n",
            t.roc_spike_detected ? "YES" : "no",
            t.roc_last,
            t.intermittent_fault ? "YES" : "no",
            static_cast<unsigned int>(t.anomaly_count),
            static_cast<unsigned int>(t.window_fill));
    BB_LOGLN("[TREND] Feature slopes:");
    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        BB_LOGF("  [%d] %-11s  slope=%+.5f/step\n",
                i, aiFeatureIndexToName(static_cast<uint8_t>(i)), t.feature_slope[i]);
    }
}

void printBleDiagnosticsToSerial() {
    const BleDiagnostics d = bleManagerGetDiagnostics();
    BB_LOGF("[BLE] conn=%s sub=%s adv=%s mtu=%u last_tx=%lu us | drops: oversize=%lu qfull=%lu invalid=%lu tx_fail=%lu\n",
            d.connected ? "YES" : "NO",
            d.subscribed ? "YES" : "NO",
            d.advertising ? "YES" : "NO",
            static_cast<unsigned int>(d.negotiated_mtu),
            static_cast<unsigned long>(d.last_tx_us),
            static_cast<unsigned long>(d.rx_dropped_oversize),
            static_cast<unsigned long>(d.rx_dropped_queue_full),
            static_cast<unsigned long>(d.rx_rejected_invalid),
            static_cast<unsigned long>(d.tx_notify_failures));
}

const char* fusionAlertProtocolTag(uint8_t alert) {
    switch (alert) {
        case FUSION_ALERT_THERMAL_VIB:        return "THERMAL+VIBRATION";
        case FUSION_ALERT_BATT_ALTERNATOR:    return "BATTERY+HIGH_LOAD";
        case FUSION_ALERT_THERMAL_ELECTRICAL: return "THERMAL+ELECTRICAL";
        case FUSION_ALERT_SUSPENSION_SHOCK:   return "SUSPENSION_SHOCK";
        case FUSION_ALERT_POWER_ANOMALY:      return "POWER_ANOMALY";
        default:                              return "NONE";
    }
}

void runAiSelfTest(char* out_reply, size_t out_len) {
    const AiModelInfo& model = aiInferenceGetModelInfo();
    if (!model.initialized) {
        BB_LOGLN("[SELFTEST] AI not initialized — cannot run self-test.");
        if (out_reply && out_len > 0) {
            snprintf(out_reply, out_len, "SELFTEST: FAIL\n");
        }
        return;
    }
    BB_LOGLN("[SELFTEST] Running manual AI self-test...");
    SensorSnapshot test_snap = {};
    test_snap.temperature_c  = 75.0f;
    test_snap.vibration_g    = 0.08f;
    test_snap.accel_mag_g    = 1.00f;
    test_snap.voltage_v      = 13.9f;
    test_snap.current_a      = 6.5f;
    test_snap.valid_flags    = SENSOR_FLAG_MODEL_READY;
    test_snap.simulated_mode = true;
    const AiInferenceResult res = aiInferenceRun(test_snap);
    if (res.valid) {
        BB_LOGF("[SELFTEST] PASS: MSE=%.6f (thr=%.6f, ratio=%.2fx) Grade=%s Conf=%.2f\n",
                res.mse, res.threshold, res.mse_ratio,
                aiGradeToString(res.grade), res.confidence);
        if (res.mse > AI_SELF_TEST_MSE_CEILING) {
            BB_LOGLN("[SELFTEST] WARNING: MSE above ceiling — model may be miscalibrated.");
            if (out_reply && out_len > 0) {
                snprintf(out_reply, out_len,
                         "SELFTEST: WARNING MSE=%.4f above ceiling\n", res.mse);
            }
        } else if (out_reply && out_len > 0) {
            snprintf(out_reply, out_len, "SELFTEST: PASS MSE=%.4f\n", res.mse);
        }
    } else {
        BB_LOGF("[SELFTEST] FAIL: classification=%s\n",
                aiClassificationToString(res.classification));
        if (out_reply && out_len > 0) {
            snprintf(out_reply, out_len, "SELFTEST: FAIL\n");
        }
    }
}

bool tryHandleSimCommand(const char* line, char* out_reply, size_t out_len) {
#if BLACKBOX_SIMULATED_SENSORS
    struct SimCmdEntry { const char* cmd; SimProfile profile; const char* label; bool reset_trend; };
    static const SimCmdEntry kSimCmds[] = {
        { "sim normal",      SIM_PROFILE_NORMAL,               "NORMAL",                        true  },
        { "sim anomaly",     SIM_PROFILE_ANOMALY_THERMAL_VIB,  "ANOMALY_THERMAL_VIB",           false },
        { "sim electrical",  SIM_PROFILE_ANOMALY_ELECTRICAL,   "ANOMALY_ELECTRICAL",            false },
        { "sim all",         SIM_PROFILE_ANOMALY_ALL_FEATURES, "ANOMALY_ALL_FEATURES",          false },
        { "sim fault_temp",  SIM_PROFILE_SENSOR_FAULT_TEMP,    "SENSOR_FAULT_TEMP",             false },
        { "sim fault_vib",   SIM_PROFILE_SENSOR_FAULT_VIB,     "SENSOR_FAULT_VIB",              false },
        { "sim drift",       SIM_PROFILE_GRADUAL_DRIFT,        "GRADUAL_DRIFT (trend test)",    false },
        { "sim overheat",    SIM_PROFILE_SIM_OVERHEAT,         "OVERHEAT (engine temp > 110C)", false },
        { "sim battery_low", SIM_PROFILE_SIM_BATTERY_LOW,      "BATTERY_LOW (12V < 11.5V)",     false },
        { "sim overcurrent", SIM_PROFILE_SIM_OVERCURRENT,      "OVERCURRENT (current > 22A)",   false },
    };
    for (size_t i = 0; i < sizeof(kSimCmds) / sizeof(kSimCmds[0]); ++i) {
        if (strcmp(line, kSimCmds[i].cmd) == 0) {
            sensorManagerSetSimProfile(kSimCmds[i].profile);
            if (kSimCmds[i].reset_trend) {
                aiTrendReset();
            }
            BB_LOGF("[SIM] Profile: %s.\n", kSimCmds[i].label);
            if (out_reply && out_len > 0) {
                snprintf(out_reply, out_len, "SIM: Profile %s\n", kSimCmds[i].label);
            }
            return true;
        }
    }
#else
    (void)line; (void)out_reply; (void)out_len;
#endif
    return false;
}

bool equalsIgnoreCase(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (tolower(static_cast<unsigned char>(*a)) !=
            tolower(static_cast<unsigned char>(*b))) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

void handleBlePlainCommand(const char* raw_line) {
    char line[ASSISTANT_MAX_QUESTION_LEN + 1];
    strncpy(line, raw_line ? raw_line : "", ASSISTANT_MAX_QUESTION_LEN);
    line[ASSISTANT_MAX_QUESTION_LEN] = '\0';

    char* cmd = line;
    while (*cmd && isspace(static_cast<unsigned char>(*cmd))) ++cmd;
    size_t len = strlen(cmd);
    while (len > 0 && isspace(static_cast<unsigned char>(cmd[len - 1]))) {
        cmd[--len] = '\0';
    }
    if (len == 0) return;

    char reply[BLE_TX_BUFFER_SIZE];

    if (equalsIgnoreCase(cmd, "ai selftest")) {
        runAiSelfTest(reply, sizeof(reply));
        bleManagerQueuePlainText(reply);
        return;
    }

    if (equalsIgnoreCase(cmd, "fusion")) {
        const FusionReport fr = aiFusionFromSnapshot(sensorManagerGetSnapshot());
        if (!fr.any_active) {
            bleManagerQueuePlainText("FUSION: Active=NO\n");
            return;
        }

        char tags[128];
        tags[0] = '\0';
        size_t pos = 0;
        const uint8_t flags[] = {
            FUSION_ALERT_THERMAL_VIB,
            FUSION_ALERT_BATT_ALTERNATOR,
            FUSION_ALERT_THERMAL_ELECTRICAL,
            FUSION_ALERT_SUSPENSION_SHOCK,
            FUSION_ALERT_POWER_ANOMALY
        };
        for (size_t i = 0; i < sizeof(flags) / sizeof(flags[0]); ++i) {
            if ((fr.alert_mask & flags[i]) != 0) {
                const char* tag = fusionAlertProtocolTag(flags[i]);
                const size_t tlen = strlen(tag);
                if (pos > 0 && pos + 1 < sizeof(tags)) {
                    tags[pos++] = ' ';
                }
                if (pos + tlen < sizeof(tags)) {
                    memcpy(tags + pos, tag, tlen);
                    pos += tlen;
                    tags[pos] = '\0';
                }
            }
        }
        if (pos > 0) {
            snprintf(reply, sizeof(reply), "FUSION: %s Active=YES\n", tags);
        } else {
            snprintf(reply, sizeof(reply), "FUSION: Active=NO\n");
        }
        bleManagerQueuePlainText(reply);
        return;
    }

    if (equalsIgnoreCase(cmd, "watchdog status")) {
        const AiWatchdogStatus& wdg = aiWatchdogGetStatus();
        snprintf(reply, sizeof(reply),
                 "WATCHDOG: Healthy=%s Fault=%s ReInitCount=%lu ConsecErrors=%lu\n",
                 wdg.healthy ? "YES" : "NO",
                 aiWatchdogFaultToString(wdg.fault),
                 static_cast<unsigned long>(wdg.total_reinit_count),
                 static_cast<unsigned long>(wdg.consecutive_errors));
        bleManagerQueuePlainText(reply);
        return;
    }

    if (equalsIgnoreCase(cmd, "ai benchmark") || equalsIgnoreCase(cmd, "benchmark")) {
        const AiBenchmarkResult bm = aiInferenceRunBenchmark(200U);
        snprintf(reply, sizeof(reply),
                 "BENCHMARK: Avg=%luus Min=%luus Max=%luus Rate=%.0f/s Weights=%luB\n",
                 static_cast<unsigned long>(bm.avg_us),
                 static_cast<unsigned long>(bm.min_us),
                 static_cast<unsigned long>(bm.max_us),
                 bm.inf_per_sec,
                 static_cast<unsigned long>(bm.total_model_bytes));
        bleManagerQueuePlainText(reply);
        return;
    }

    if (equalsIgnoreCase(cmd, "memory") || equalsIgnoreCase(cmd, "storage")) {
        const AiModelInfo& model = aiInferenceGetModelInfo();
        snprintf(reply, sizeof(reply),
                 "STORAGE: Sketch=%luB FreeSlot=%luB Heap=%luB Models=%luB Scratch=%uB\n",
                 static_cast<unsigned long>(ESP.getSketchSize()),
                 static_cast<unsigned long>(ESP.getFreeSketchSpace()),
                 static_cast<unsigned long>(ESP.getFreeHeap()),
                 static_cast<unsigned long>(model.total_model_size_bytes),
                 static_cast<unsigned int>(model.arena_used_bytes));
        bleManagerQueuePlainText(reply);
        return;
    }

    if (equalsIgnoreCase(cmd, "calibrate start") || equalsIgnoreCase(cmd, "cal start")) {
        if (blackboxStartCalibration()) {
            snprintf(reply, sizeof(reply), "CALIBRATE: 0/%d samples\n", CALIBRATION_MIN_SAMPLES);
            bleManagerQueuePlainText(reply);
        } else {
            const BlackBoxState& st = blackboxGetState();
            snprintf(reply, sizeof(reply), "CALIBRATE: %u/%d samples\n",
                     static_cast<unsigned int>(st.calibration_sample_count),
                     CALIBRATION_MIN_SAMPLES);
            bleManagerQueuePlainText(reply);
        }
        return;
    }

    if (equalsIgnoreCase(cmd, "calibrate abort") || equalsIgnoreCase(cmd, "cal abort")) {
        blackboxAbortCalibration();
        const BlackBoxState& st = blackboxGetState();
        bleManagerQueueCalibrationStatus(false, 0, CALIBRATION_MIN_SAMPLES, st.frozen_threshold);
        return;
    }

    if (equalsIgnoreCase(cmd, "calibrate status") ||
        equalsIgnoreCase(cmd, "cal status") ||
        equalsIgnoreCase(cmd, "calibration status")) {
        const BlackBoxState& st = blackboxGetState();
        if (st.calibration_active) {
            snprintf(reply, sizeof(reply), "CALIBRATE: %u/%d samples\n",
                     static_cast<unsigned int>(st.calibration_sample_count),
                     CALIBRATION_MIN_SAMPLES);
            bleManagerQueuePlainText(reply);
        } else {
            bleManagerQueueCalibrationStatus(
                false,
                st.calibration_sample_count,
                CALIBRATION_MIN_SAMPLES,
                st.frozen_threshold
            );
        }
        return;
    }

    if (tryHandleSimCommand(cmd, reply, sizeof(reply))) {
        bleManagerQueuePlainText(reply);
        return;
    }

    // Any other plain-text input -> assistant NLP answer sent as newline-terminated text
    AssistantResponse resp;
    assistantHandleQuestion(cmd, bleManagerIsConnected(), bleManagerIsAdvertising(), &resp);
    bleManagerQueuePlainText(resp.answer);
}

void handleSerialLine(const char* line) {
    while (*line && isspace(static_cast<unsigned char>(*line))) ++line;
    if (*line == '\0') return;

    // Built-in commands
    if (strcmp(line, "events") == 0) {
        printRecentEventsToSerial();
        return;
    }
    if (strcmp(line, "ble") == 0) {
        printBleDiagnosticsToSerial();
        return;
    }
    if (strcmp(line, "trend") == 0) {
        printTrendReport();
        return;
    }
    if (strcmp(line, "ai trace") == 0) {
        g_ai_diag_one_shot = true;
        BB_LOGLN("[AI] One-shot diagnostic trace armed.");
        return;
    }
    if (strcmp(line, "ai diag on") == 0) {
        g_ai_diag_continuous = true;
        BB_LOGLN("[AI] Continuous diagnostic trace ENABLED.");
        return;
    }
    if (strcmp(line, "ai diag off") == 0) {
        g_ai_diag_continuous = false;
        BB_LOGLN("[AI] Continuous diagnostic trace DISABLED.");
        return;
    }
    if (strcmp(line, "calibrate start") == 0 || strcmp(line, "cal start") == 0) {
        if (!blackboxStartCalibration()) {
            BB_LOGLN("[CAL] Calibration already active or could not start.");
        }
        return;
    }
    if (strcmp(line, "calibrate abort") == 0 || strcmp(line, "cal abort") == 0) {
        blackboxAbortCalibration();
        return;
    }
    if (strcmp(line, "calibrate status") == 0 ||
        strcmp(line, "cal status") == 0 ||
        strcmp(line, "calibration status") == 0) {
        const BlackBoxState& st = blackboxGetState();
        if (st.calibration_active) {
            BB_LOGF("[CAL] Active: %u/%d samples, max_mse=%.6f\n",
                    static_cast<unsigned int>(st.calibration_sample_count),
                    CALIBRATION_MIN_SAMPLES,
                    st.calibration_mse_max);
        } else {
            BB_LOGF("[CAL] Idle. Threshold=%.6f (%s)\n",
                    st.frozen_threshold,
                    st.threshold_from_nvs ? "NVS" : "default");
        }
        return;
    }

    if (tryHandleSimCommand(line, nullptr, 0)) {
        return;
    }

    if (strcmp(line, "ai selftest") == 0) {
        runAiSelfTest(nullptr, 0);
        return;
    }

    if (strcmp(line, "ai benchmark") == 0 || strcmp(line, "benchmark") == 0) {
        const AiBenchmarkResult bm = aiInferenceRunBenchmark(200U);
        BB_LOGF("[BENCH] %u iters @ %lu MHz | avg=%lu us min=%lu us max=%lu us | %.0f inf/s | %lu B weights\n",
                static_cast<unsigned int>(bm.iterations),
                static_cast<unsigned long>(ESP.getCpuFreqMHz()),
                static_cast<unsigned long>(bm.avg_us),
                static_cast<unsigned long>(bm.min_us),
                static_cast<unsigned long>(bm.max_us),
                bm.inf_per_sec,
                static_cast<unsigned long>(bm.total_model_bytes));
        return;
    }

    if (strcmp(line, "memory") == 0 || strcmp(line, "storage") == 0) {
        const AiModelInfo& model = aiInferenceGetModelInfo();
        BB_LOGF("[STORAGE] Sketch=%lu B | FreeSlot=%lu B | FreeHeap=%lu B | DualAI=%lu B | Scratch=%u B\n",
                static_cast<unsigned long>(ESP.getSketchSize()),
                static_cast<unsigned long>(ESP.getFreeSketchSpace()),
                static_cast<unsigned long>(ESP.getFreeHeap()),
                static_cast<unsigned long>(model.total_model_size_bytes),
                static_cast<unsigned int>(model.arena_used_bytes));
        return;
    }

    if (strcmp(line, "fusion") == 0) {
        const SensorSnapshot& snap = sensorManagerGetSnapshot();
        const FusionReport fr = aiFusionFromSnapshot(snap);
        BB_LOGF("[FUSION] Active=%s AlertMask=0x%02X Dominant=%s\n",
                fr.any_active ? "YES" : "NO",
                static_cast<unsigned int>(fr.alert_mask),
                fr.dominant_label);
        BB_LOGF("[FUSION] ThermalVibIdx=%.3f BattStress=%.3f PowerW=%.1f (ratio=%.2fx)\n",
                fr.thermal_vib_index, fr.batt_load_stress, fr.power_w, fr.power_ratio);
        return;
    }

    // All other input → assistant NLP handler
    AssistantResponse resp;
    assistantHandleQuestion(
        line,
        bleManagerIsConnected(),
        bleManagerIsAdvertising(),
        &resp
    );
    BB_LOGF("[QA] cmd=%s valid=%s parse=%lu us\n",
            assistantCommandToString(resp.command),
            resp.valid ? "true" : "false",
            static_cast<unsigned long>(resp.parse_time_us));
    BB_LOGF("[QA] %s\n", resp.answer);
}

void pollSerialConsole() {
    uint8_t bytes_processed = 0;
    while (bytes_processed < kMaxSerialBytesPerPoll && Serial.available() > 0) {
        const int raw = Serial.read();
        if (raw < 0) break;
        bytes_processed++;

        const char ch = static_cast<char>(raw);
        if (ch == '\r') continue;

        if (ch == '\n') {
            if (g_serial_overflowed) {
                g_serial_len        = 0;
                g_serial_overflowed = false;
                BB_LOGLN("[SERIAL] Oversized input discarded.");
            } else if (g_serial_len > 0) {
                g_serial_buf[g_serial_len] = '\0';
                handleSerialLine(g_serial_buf);
                g_serial_len = 0;
            }
        } else if (!g_serial_overflowed) {
            if (g_serial_len < ASSISTANT_MAX_QUESTION_LEN) {
                g_serial_buf[g_serial_len++] = ch;
            } else {
                g_serial_overflowed = true;
                g_serial_len        = 0;
            }
        }
    }
}

void updateStatusLed(uint32_t now_ms, SystemOperatingStatus status) {
    // Solid LED on ANOMALY or ANOMALY_RISING
    if (status == SYS_STATUS_ANOMALY || status == SYS_STATUS_ANOMALY_RISING) {
        if (!g_led_state) {
            g_led_state = true;
            digitalWrite(PIN_STATUS_LED, HIGH);
        }
        return;
    }

    // Fast blink on fault or AI not ready
    const uint32_t period_ms =
        (status == SYS_STATUS_SENSOR_FAULT || status == SYS_STATUS_AI_FAULT || !g_ai_ready)
            ? 150UL
            : (status == SYS_STATUS_ANOMALY_PENDING) ? 200UL  // Medium blink on pending
            : (status == SYS_STATUS_CALIBRATING)     ? 300UL  // Calibration blink
            : (status == SYS_STATUS_DEGRADED)        ? 400UL  // Degraded mode blink
            : INTERVAL_HEARTBEAT_LED_MS;                       // Normal heartbeat

    if (static_cast<uint32_t>(now_ms - g_last_led_ms) >= period_ms) {
        g_last_led_ms = now_ms;
        g_led_state   = !g_led_state;
        digitalWrite(PIN_STATUS_LED, g_led_state ? HIGH : LOW);
    }
}

} // namespace

// ============================================================================
// SETUP
// ============================================================================

void setup() {
    pinMode(PIN_STATUS_LED, OUTPUT);
    digitalWrite(PIN_STATUS_LED, LOW);

#ifdef ESP32
    rng_seed(esp_random(), micros());
#else
    rng_seed(0x9E3779B9u, micros());
#endif

    // 1. Serial
    Serial.begin(SERIAL_BAUD_RATE);
    const uint32_t serial_start = millis();
    while (!Serial && static_cast<uint32_t>(millis() - serial_start) < 1000UL) {
        yield();
    }

    // 2. Sensor Manager
    sensorManagerInit();
    {
        const SensorSnapshot& init_snap = sensorManagerGetSnapshot();
        g_sensors_init_ok =
            init_snap.max6675_ready &&
            init_snap.mpu6050_ready &&
            init_snap.ina219_ready;
        if (!g_sensors_init_ok) {
            BB_LOGLN("[BOOT] WARNING: One or more sensors failed init — will run in degraded mode.");
        }
    }

    // 3. TinyML AI Inference Engine (init before blackboxInit so NVS threshold is not overwritten)
    g_ai_ready = aiInferenceInit();
    if (!g_ai_ready) {
        BB_LOGF("[BOOT] CRITICAL: AI init failed (%s). AI disabled; diagnostics remain active.\n",
                aiInitErrorToString(aiInferenceGetModelInfo().init_error));
    }

    // 4. Black-Box Event Manager (loads NVS threshold and boot count)
    blackboxInit();

    // 4a. AI Watchdog — monitors frozen MSE, stuck inference, re-init
    aiWatchdogInit();

    // 5. BLE
    g_ble_ready = bleManagerInit();
    if (!g_ble_ready) {
        BB_LOGLN("[BOOT] WARNING: BLE init failed. Local monitoring continues.");
    }

    const uint32_t now_ms = millis();
    g_last_cycle_ms      = now_ms;
    g_last_status_ms     = now_ms;
    g_last_led_ms        = now_ms;
    g_last_trend_ms      = now_ms;
    g_last_processed_seq = 0;

    printBootSummary();
}

// ============================================================================
// MAIN LOOP
// ============================================================================

void loop() {
    const uint32_t now_ms = millis();

    // --- Non-blocking Serial console ---
    pollSerialConsole();

    // --- 1. Non-blocking sensor acquisition ---
    sensorManagerUpdate(now_ms);

    // --- 2. AI inference cycle (runs only on fresh sensor snapshots) ---
    if (static_cast<uint32_t>(now_ms - g_last_cycle_ms) >= INTERVAL_AI_INFERENCE_MS) {
        const SensorSnapshot& snap = sensorManagerGetSnapshot();

        if (snap.sample_seq != g_last_processed_seq) {
            g_last_cycle_ms      = now_ms;
            g_last_processed_seq = snap.sample_seq;

            AiInferenceResult ai_res;

            if (!validateSensorData(snap) && !validateSensorDataMinimum(snap)) {
                // All required sensors down: skip inference, log sensor fault
                ai_res = makeSkippedAiResult(AI_CLASS_SKIPPED_INVALID_SENSOR, now_ms);
            } else if (!g_ai_ready) {
                // AI engine failed init
                ai_res = makeSkippedAiResult(AI_CLASS_ERROR, now_ms);
            } else {
                // Execute 5-feature INT8 inference with confidence + trend
                ai_res = aiInferenceRun(snap);
            }

            // Feed AI watchdog — detects stuck/frozen model, triggers re-init if needed
            aiWatchdogFeed(ai_res.valid, ai_res.mse, now_ms);

            // AI diagnostic trace
            if (g_ai_diag_one_shot || g_ai_diag_continuous) {
                g_ai_diag_one_shot = false;
                aiInferencePrintDiagnostic(snap, ai_res);
                aiInferencePrintContributions(ai_res);
                // Also print watchdog status in diagnostic mode
                const AiWatchdogStatus& wdg = aiWatchdogGetStatus();
                BB_LOGF("[WDG] fault=%s healthy=%s consec_err=%u frozen=%u reinit=%lu\n",
                        aiWatchdogFaultToString(wdg.fault),
                        wdg.healthy ? "YES" : "NO",
                        static_cast<unsigned int>(wdg.consecutive_errors),
                        static_cast<unsigned int>(wdg.frozen_mse_count),
                        static_cast<unsigned long>(wdg.total_reinit_count));
            }

            // State machine + event ring update
            static bool     s_was_calibrating   = false;
            static uint16_t s_last_cal_reported = 0;
            const bool cal_before = blackboxGetState().calibration_active;
            const bool raise_alert = blackboxProcessCycle(snap, ai_res);
            const BlackBoxState& st_after = blackboxGetState();

            if (st_after.calibration_active) {
                if (!cal_before) {
                    s_last_cal_reported = 0;
                }
                if (g_ble_ready &&
                    st_after.calibration_sample_count >= s_last_cal_reported + 10U) {
                    s_last_cal_reported = st_after.calibration_sample_count;
                    char cal_msg[64];
                    snprintf(cal_msg, sizeof(cal_msg), "CALIBRATE: %u/%d samples\n",
                             static_cast<unsigned int>(st_after.calibration_sample_count),
                             CALIBRATION_MIN_SAMPLES);
                    bleManagerQueuePlainText(cal_msg);
                }
                s_was_calibrating = true;
            } else if (s_was_calibrating) {
                s_was_calibrating   = false;
                s_last_cal_reported = 0;
                if (g_ble_ready && blackboxGetCalibrationResult() > 0.0f) {
                    char cal_msg[96];
                    snprintf(cal_msg, sizeof(cal_msg),
                             "CALIBRATE: Threshold updated to %.6f (saved to NVS)\n",
                             st_after.frozen_threshold);
                    bleManagerQueuePlainText(cal_msg);
                }
            }

            if (raise_alert && g_ble_ready) {
                bleManagerQueueAnomalyAlert(ai_res.mse, ai_res.threshold, now_ms);
            }

            // Periodic trend log
            if (static_cast<uint32_t>(now_ms - g_last_trend_ms) >= INTERVAL_TREND_UPDATE_MS) {
                g_last_trend_ms = now_ms;
                // Compute trend (auto-triggered by aiTrendPush inside aiInferenceRun)
                const TrendReport& trend = aiTrendCompute();
                if (trend.direction == TREND_RISING && trend.roc_spike_detected) {
                    BB_LOGF("[TREND] RISING | slope=%.5f | spike=%.5f | anom=%u/%u\n",
                            trend.mse_slope, trend.roc_last,
                            static_cast<unsigned int>(trend.anomaly_count),
                            static_cast<unsigned int>(trend.window_fill));
                }
            }
        }
    }

    // --- 3. BLE assistant Q&A & diagnostic commands ---
    if (g_ble_ready && bleManagerCanAcceptResponse() && bleManagerCanAcceptPlainText()) {
        BleQuestionRequest req;
        if (bleManagerPollQuestion(&req)) {
            if (req.is_json) {
                AssistantResponse resp;
                assistantHandleQuestion(
                    req.message,
                    bleManagerIsConnected(),
                    bleManagerIsAdvertising(),
                    &resp
                );
                bleManagerQueueQuestionResponse(req.id, resp.answer, resp.valid);
            } else {
                handleBlePlainCommand(req.message);
            }
        }
    }

    // --- 4. 1 Hz BLE live status telemetry ---
    if (g_ble_ready &&
        static_cast<uint32_t>(now_ms - g_last_status_ms) >= INTERVAL_BLE_STATUS_MS) {
        g_last_status_ms = now_ms;
        const BlackBoxState& st = blackboxGetState();
        bleManagerQueueLiveStatus(st.latest_sensors, st.latest_ai, st.operating_status);
    }

    // --- 5. BLE housekeeping ---
    if (g_ble_ready) {
        bleManagerUpdate(now_ms);
    }

    // --- 6. Status LED ---
    updateStatusLed(now_ms, blackboxGetState().operating_status);
}
