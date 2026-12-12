#include <Arduino.h>
#include <ctype.h>
#include <math.h>
#include <string.h>

#include "blackbox_config.h"
#include "sensor_manager.h"
#include "ai_inference.h"
#include "blackbox_manager.h"
#include "assistant_engine.h"
#include "ble_manager.h"

namespace {

constexpr uint8_t kMaxSerialBytesPerPoll = 64U;

// Startup initialization status flags only (use validateSensorData() for live health)
bool g_sensors_init_ok = false;
bool g_ai_ready        = false;
bool g_ble_ready       = false;

uint32_t g_last_cycle_ms      = 0;
uint32_t g_last_status_ms     = 0;
uint32_t g_last_led_ms        = 0;
uint32_t g_last_processed_seq = 0;
bool     g_led_state          = false;

// Fixed-size non-blocking Serial command buffer with overflow discard latch
char   g_serial_buf[ASSISTANT_MAX_QUESTION_LEN + 1];
size_t g_serial_len        = 0;
bool   g_serial_overflowed = false;

AiInferenceResult makeSkippedAiResult(AiClassification cls, uint32_t now_ms) {
    AiInferenceResult res;
    memset(&res, 0, sizeof(res));
    res.classification        = cls;
    res.alert_state           = AI_ALERT_NONE;
    res.valid                 = false;
    res.raw_anomaly           = false;
    res.alert_triggered       = false;
    res.alert_onset           = false;
    res.mse                   = NAN;
    res.threshold             = AI_ANOMALY_THRESHOLD;
    res.inference_time_us     = 0;
    res.consecutive_anomalies = 0;
    res.timestamp_ms          = now_ms;
    res.primary_error_feature = 255;
    return res;
}

void printBootSummary() {
    const SensorSnapshot& snap = sensorManagerGetSnapshot();
    const AiModelInfo& model   = aiInferenceGetModelInfo();

    BB_LOGLN("\n============================================================");
    BB_LOGLN("  AUTONOMOUS BLACK-BOX & CRASH INVESTIGATOR (ESP32-WROOM-32)");
    BB_LOGLN("============================================================");
    BB_LOGF("Chip: %s rev %d | CPU: %lu MHz | Flash: %lu KB\n",
            ESP.getChipModel(),
            ESP.getChipRevision(),
            static_cast<unsigned long>(ESP.getCpuFreqMHz()),
            static_cast<unsigned long>(ESP.getFlashChipSize() / 1024UL));
    BB_LOGF("Sensors Init: %s | Mode: %s | MAX6675=%s MPU6050=%s INA219=%s\n",
            g_sensors_init_ok ? "ALL_INIT_OK" : "PARTIAL_OR_FAULT",
            snap.simulated_mode ? "SIMULATED" : "REAL_HW",
            snap.max6675_ready ? "OK" : sensorErrorToString(snap.temp_err),
            snap.mpu6050_ready ? "OK" : sensorErrorToString(snap.vib_err),
            snap.ina219_ready  ? "OK" : sensorErrorToString(snap.volt_err));
    BB_LOGF("AI Model: %s (%s) | Arena: %u / %u B | Threshold: %.6f\n",
            model.initialized ? "READY" : "FAILED",
            aiInitErrorToString(model.init_error),
            static_cast<unsigned int>(model.arena_used_bytes),
            static_cast<unsigned int>(model.arena_total_bytes),
            model.threshold);
    BB_LOGF("BLE: %s | Name: %s | Advertising: %s\n",
            g_ble_ready ? "READY" : "FAILED",
            BLE_DEVICE_NAME,
            bleManagerIsAdvertising() ? "YES" : "NO");
    BB_LOGF("Heap Free: %lu B | Min Free Heap: %lu B\n",
            static_cast<unsigned long>(ESP.getFreeHeap()),
            static_cast<unsigned long>(ESP.getMinFreeHeap()));
    BB_LOGLN("Serial commands: 'sim normal', 'sim anomaly', 'sim fault', 'events', 'ble', or ask any question.");
    BB_LOGLN("============================================================\n");
}

void printRecentEventsToSerial() {
    const uint8_t count = blackboxGetEventCount();
    BB_LOGF("[EVENTS] Stored in RAM: %u / %u\n",
            static_cast<unsigned int>(count),
            static_cast<unsigned int>(blackboxGetEventCapacity()));
    for (uint8_t i = 0; i < count; ++i) {
        BlackBoxEvent evt;
        if (blackboxGetRecentEvent(i, &evt)) {
            char up_str[24];
            blackboxFormatUptime(evt.uptime_ms, up_str, sizeof(up_str));
            BB_LOGF("  #%lu [%s] @ %s | AI=%s | MSE=%.6f | flags=0x%02X\n",
                    static_cast<unsigned long>(evt.seq_id),
                    blackboxEventTypeToString(evt.type),
                    up_str,
                    aiClassificationToString(evt.ai_class),
                    evt.mse,
                    evt.sensor_valid_flags);
        }
    }
}

void printBleDiagnosticsToSerial() {
    const BleDiagnostics d = bleManagerGetDiagnostics();
    BB_LOGF("[BLE] conn=%s sub=%s adv=%s mtu=%u last_tx=%lu us | drops: oversize=%lu qfull=%lu invalid=%lu\n",
            d.connected ? "YES" : "NO",
            d.subscribed ? "YES" : "NO",
            d.advertising ? "YES" : "NO",
            static_cast<unsigned int>(d.negotiated_mtu),
            static_cast<unsigned long>(d.last_tx_us),
            static_cast<unsigned long>(d.rx_dropped_oversize),
            static_cast<unsigned long>(d.rx_dropped_queue_full),
            static_cast<unsigned long>(d.rx_rejected_invalid));
}

void handleSerialLine(const char* line) {
    while (*line && isspace(static_cast<unsigned char>(*line))) {
        ++line;
    }
    if (*line == '\0') {
        return;
    }

    if (strcmp(line, "events") == 0) {
        printRecentEventsToSerial();
        return;
    }

    if (strcmp(line, "ble") == 0) {
        printBleDiagnosticsToSerial();
        return;
    }

#if BLACKBOX_SIMULATED_SENSORS
    if (strcmp(line, "sim normal") == 0) {
        sensorManagerSetSimProfile(SIM_PROFILE_NORMAL);
        BB_LOGLN("[SIM] Switched to SIM_PROFILE_NORMAL.");
        return;
    }
    if (strcmp(line, "sim anomaly") == 0) {
        sensorManagerSetSimProfile(SIM_PROFILE_ANOMALY_THERMAL_VIB);
        BB_LOGLN("[SIM] Switched to SIM_PROFILE_ANOMALY_THERMAL_VIB.");
        return;
    }
    if (strcmp(line, "sim fault") == 0) {
        sensorManagerSetSimProfile(SIM_PROFILE_SENSOR_FAULT_TEMP);
        BB_LOGLN("[SIM] Switched to SIM_PROFILE_SENSOR_FAULT_TEMP.");
        return;
    }
#endif

    AssistantResponse resp;
    assistantHandleQuestion(
        line,
        bleManagerIsConnected(),
        bleManagerIsAdvertising(),
        &resp
    );
    BB_LOGF("[QA] cmd=%s | valid=%s | parse=%lu us\n",
            assistantCommandToString(resp.command),
            resp.valid ? "true" : "false",
            static_cast<unsigned long>(resp.parse_time_us));
    BB_LOGF("[QA] %s\n", resp.answer);
}

// Bounded non-blocking Serial reader: max 64 bytes/call, discards oversized lines completely
void pollSerialConsole() {
    uint8_t bytes_processed = 0;
    while (bytes_processed < kMaxSerialBytesPerPoll && Serial.available() > 0) {
        const int raw = Serial.read();
        if (raw < 0) {
            break;
        }
        bytes_processed++;

        const char ch = static_cast<char>(raw);
        if (ch == '\r') {
            continue;
        }
        if (ch == '\n') {
            if (g_serial_overflowed) {
                g_serial_len        = 0;
                g_serial_overflowed = false;
                BB_LOGLN("[SERIAL] Discarded oversized input line (exceeded max length).");
            } else if (g_serial_len > 0) {
                g_serial_buf[g_serial_len] = '\0';
                handleSerialLine(g_serial_buf);
                g_serial_len = 0;
            }
        } else if (!g_serial_overflowed) {
            if (g_serial_len < ASSISTANT_MAX_QUESTION_LEN) {
                g_serial_buf[g_serial_len++] = ch;
            } else {
                // Latch overflow and discard all remaining bytes until '\n'
                g_serial_overflowed = true;
                g_serial_len        = 0;
            }
        }
    }
}

void updateStatusLed(uint32_t now_ms, SystemOperatingStatus status) {
    if (status == SYS_STATUS_ANOMALY) {
        if (!g_led_state) {
            g_led_state = true;
            digitalWrite(PIN_STATUS_LED, HIGH);
        }
        return;
    }

    const uint32_t period_ms =
        (status == SYS_STATUS_SENSOR_FAULT || status == SYS_STATUS_AI_FAULT || !g_ai_ready)
            ? 150UL
            : INTERVAL_HEARTBEAT_LED_MS;

    if (static_cast<uint32_t>(now_ms - g_last_led_ms) >= period_ms) {
        g_last_led_ms = now_ms;
        g_led_state = !g_led_state;
        digitalWrite(PIN_STATUS_LED, g_led_state ? HIGH : LOW);
    }
}

} // namespace

void setup() {
    pinMode(PIN_STATUS_LED, OUTPUT);
    digitalWrite(PIN_STATUS_LED, LOW);

    // 1. Initialize Serial communication (bounded wait so battery boot never hangs)
    Serial.begin(SERIAL_BAUD_RATE);
    const uint32_t serial_start = millis();
    while (!Serial && static_cast<uint32_t>(millis() - serial_start) < 1000UL) {
        yield();
    }

    // 2. Initialize Sensor Manager (void interface; inspect snapshot for startup init status only)
    sensorManagerInit();
    {
        const SensorSnapshot& init_snap = sensorManagerGetSnapshot();
        g_sensors_init_ok =
            init_snap.max6675_ready &&
            init_snap.mpu6050_ready &&
            init_snap.ina219_ready;
        if (!g_sensors_init_ok) {
            BB_LOGLN("[BOOT] WARNING: One or more required sensors failed initialization. Inference will be skipped until valid readings exist.");
        }
    }

    // 3. Initialize Black-Box Event Manager (volatile SRAM circular buffer)
    blackboxInit();

    // 4. Initialize TinyML INT8 Inference Engine (handled independently from sensors & BLE)
    g_ai_ready = aiInferenceInit();
    if (!g_ai_ready) {
        BB_LOGF("[BOOT] CRITICAL: AI initialization failed (%s). AI inference disabled; diagnostics remain active.\n",
                aiInitErrorToString(aiInferenceGetModelInfo().init_error));
    }

    // 5. Initialize BLE Communication Manager (handled independently from sensors & AI)
    g_ble_ready = bleManagerInit();
    if (!g_ble_ready) {
        BB_LOGLN("[BOOT] WARNING: BLE initialization failed. Autonomous local monitoring will continue.");
    }

    const uint32_t now_ms = millis();
    g_last_cycle_ms      = now_ms;
    g_last_status_ms     = now_ms;
    g_last_led_ms        = now_ms;
    g_last_processed_seq = 0;

    printBootSummary();
}

void loop() {
    const uint32_t now_ms = millis();

    // Bounded non-blocking local Serial console (max 64 bytes per loop iteration)
    pollSerialConsole();

    // 1. Non-blocking sensor acquisition (independent of BLE and AI init)
    sensorManagerUpdate(now_ms);

    // 2. Controlled monitoring & AI inference cycle (runs only on fresh sensor updates)
    if (static_cast<uint32_t>(now_ms - g_last_cycle_ms) >= INTERVAL_AI_INFERENCE_MS) {
        const SensorSnapshot& snap = sensorManagerGetSnapshot();

        if (snap.sample_seq != g_last_processed_seq) {
            g_last_cycle_ms      = now_ms;
            g_last_processed_seq = snap.sample_seq;

            AiInferenceResult ai_res;
            if (!validateSensorData(snap)) {
                // Required sensor data is invalid or unavailable: NEVER run inference.
                // Still pass skipped result to blackboxProcessCycle() so sensor faults are logged.
                ai_res = makeSkippedAiResult(AI_CLASS_SKIPPED_INVALID_SENSOR, now_ms);
            } else if (!g_ai_ready) {
                // AI engine failed initialization: skip inference and report AI fault cleanly.
                ai_res = makeSkippedAiResult(AI_CLASS_ERROR, now_ms);
            } else {
                // All 3 required features valid and AI engine ready: execute local INT8 inference.
                ai_res = aiInferenceRun(snap);
            }

            // blackboxProcessCycle() handles sensor faults, AI faults, anomaly onset, and recovery.
            const bool raise_alert = blackboxProcessCycle(snap, ai_res);

            if (raise_alert && g_ble_ready) {
                // Priority 1: Immediate BLE anomaly alert on confirmed onset
                bleManagerQueueAnomalyAlert(ai_res.mse, ai_res.threshold, now_ms);
            }
        }
    }

    // 3. Process incoming BLE assistant questions without blocking monitoring
    if (g_ble_ready && bleManagerCanAcceptResponse()) {
        BleQuestionRequest req;
        if (bleManagerPollQuestion(&req)) {
            AssistantResponse resp;
            assistantHandleQuestion(
                req.message,
                bleManagerIsConnected(),
                bleManagerIsAdvertising(),
                &resp
            );

            // Priority 2: Enqueue matched JSON response
            bleManagerQueueQuestionResponse(req.id, resp.answer, resp.valid);
        }
    }

    // 4. Periodic 1 Hz BLE live status telemetry (Priority 3)
    if (g_ble_ready &&
        static_cast<uint32_t>(now_ms - g_last_status_ms) >= INTERVAL_BLE_STATUS_MS) {
        g_last_status_ms = now_ms;
        const BlackBoxState& st = blackboxGetState();
        bleManagerQueueLiveStatus(st.latest_sensors, st.latest_ai, st.operating_status);
    }

    // 5. Non-blocking BLE housekeeping (disconnect cleanup, re-advertising, chunked TX)
    if (g_ble_ready) {
        bleManagerUpdate(now_ms);
    }

    // 6. Non-blocking visual status LED heartbeat
    updateStatusLed(now_ms, blackboxGetState().operating_status);
}
