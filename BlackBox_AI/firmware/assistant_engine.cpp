#include "assistant_engine.h"

#include <Arduino.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "sensor_manager.h"
#include "ai_inference.h"
#include "blackbox_manager.h"

namespace {

uint32_t g_last_parse_time_us = 0;

// Normalize input into lowercase, space-padded ASCII tokens (fixed buffer)
void normalizeQuestion(const char* src, char* dst, size_t dst_size) {
    if (!dst || dst_size < 4) {
        return;
    }
    size_t pos = 0;
    dst[pos++] = ' ';
    bool prev_space = true;

    if (src) {
        for (size_t i = 0; src[i] != '\0' && pos < dst_size - 2; ++i) {
            const unsigned char ch = static_cast<unsigned char>(src[i]);
            if (isalnum(ch)) {
                dst[pos++] = static_cast<char>(tolower(ch));
                prev_space = false;
            } else if (!prev_space) {
                dst[pos++] = ' ';
                prev_space = true;
            }
        }
    }

    if (!prev_space && pos < dst_size - 1) {
        dst[pos++] = ' ';
    }
    dst[pos] = '\0';
}

inline bool hasSub(const char* norm, const char* pat) {
    return (strstr(norm, pat) != nullptr);
}

bool hasWord(const char* norm, const char* word) {
    char padded[32];
    const int n = snprintf(padded, sizeof(padded), " %s ", word);
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(padded)) {
        return false;
    }
    return (strstr(norm, padded) != nullptr);
}

void formatFloatOrNA(float v, bool valid, int decimals, char* buf, size_t len) {
    if (!valid || isnan(v) || isinf(v)) {
        snprintf(buf, len, "N/A");
    } else {
        snprintf(buf, len, "%.*f", decimals, v);
    }
}

} // namespace

AssistantCommand assistantParseCommand(const char* raw_question) {
    char norm[ASSISTANT_MAX_QUESTION_LEN + 4];
    normalizeQuestion(raw_question, norm, sizeof(norm));

    if (strlen(norm) <= 2) {
        return CMD_UNKNOWN;
    }

    int scores[CMD_HELP + 1];
    memset(scores, 0, sizeof(scores));

    // --- Category A: Live Sensor Readings ---
    if (hasSub(norm, "temp") || hasWord(norm, "hot") || hasWord(norm, "heat") ||
        hasSub(norm, "thermocouple") || hasSub(norm, "thermal") || hasSub(norm, "celsius")) {
        scores[CMD_GET_TEMPERATURE] += 10;
    }

    if (hasSub(norm, "vibrat") || hasSub(norm, "shake") || hasSub(norm, "accel") ||
        hasWord(norm, "mpu") || hasWord(norm, "mpu6050") || hasWord(norm, "imu")) {
        scores[CMD_GET_VIBRATION] += 10;
    }

    if (hasSub(norm, "volt") || hasWord(norm, "battery") || hasWord(norm, "batt") ||
        hasWord(norm, "power") || hasWord(norm, "lipo")) {
        scores[CMD_GET_VOLTAGE] += 10;
    }

    const bool has_amp_word = hasWord(norm, "amp") || hasWord(norm, "amps");
    if (hasWord(norm, "current") || has_amp_word || hasWord(norm, "draw") ||
        hasWord(norm, "consumption") || hasWord(norm, "ina219")) {
        if (!hasSub(norm, "temp") && !hasSub(norm, "vibrat") &&
            !hasSub(norm, "volt") && !hasWord(norm, "status") &&
            !hasWord(norm, "score") && !hasWord(norm, "mse")) {
            scores[CMD_GET_CURRENT] += 10;
        }
        if (has_amp_word || hasWord(norm, "consumption") || hasWord(norm, "draw")) {
            scores[CMD_GET_CURRENT] += 12;
        }
    }

    // --- Category B: AI Information & Anomaly Explanation ---
    if (hasSub(norm, "threshold") || hasWord(norm, "cutoff") || hasSub(norm, "mse limit")) {
        scores[CMD_GET_THRESHOLD] += 16;
    }

    if (hasWord(norm, "mse") || hasWord(norm, "score") || hasSub(norm, "reconstruct") ||
        hasSub(norm, "classification") || hasSub(norm, "inference")) {
        scores[CMD_GET_AI_STATUS] += 11;
    }

    if ((hasWord(norm, "why") || hasSub(norm, "explain") || hasWord(norm, "reason") ||
         hasWord(norm, "cause")) &&
        (hasSub(norm, "anomal") || hasWord(norm, "alert") || hasWord(norm, "problem") ||
         hasWord(norm, "fault") || hasWord(norm, "warning") || hasWord(norm, "detect"))) {
        scores[CMD_EXPLAIN_LAST_ANOMALY] += 20;
    }

    // --- Category D: Black-Box History & Counts ---
    if ((hasSub(norm, "how many") || hasWord(norm, "count") || hasWord(norm, "total") ||
         hasWord(norm, "number")) &&
        (hasSub(norm, "anomal") || hasWord(norm, "alert") || hasWord(norm, "problem"))) {
        scores[CMD_GET_ANOMALY_COUNT] += 18;
    }

    if ((hasWord(norm, "last") || hasWord(norm, "latest") || hasWord(norm, "previous")) &&
        (hasSub(norm, "anomal") || hasWord(norm, "problem") || hasWord(norm, "alert") ||
         hasWord(norm, "issue"))) {
        scores[CMD_GET_LAST_ANOMALY] += 15;
    }

    if (hasWord(norm, "event") || hasWord(norm, "events") || hasWord(norm, "history") ||
        hasWord(norm, "log") || hasWord(norm, "logs") || hasSub(norm, "black box") ||
        hasSub(norm, "blackbox")) {
        scores[CMD_GET_RECENT_EVENTS] += 13;
        if (hasWord(norm, "recent") || hasWord(norm, "latest") || hasWord(norm, "last")) {
            scores[CMD_GET_RECENT_EVENTS] += 4;
        }
    }

    // --- Category C & E: System Health, Sensors, Uptime, Diagnostics ---
    if (hasSub(norm, "sensor") || hasSub(norm, "hardware") || hasSub(norm, "disconnect") ||
        hasSub(norm, "failure") || hasSub(norm, "fault")) {
        if (hasWord(norm, "working") || hasWord(norm, "health") || hasWord(norm, "ok") ||
            hasWord(norm, "connected") || hasSub(norm, "sensor")) {
            scores[CMD_GET_SENSOR_HEALTH] += 14;
        }
    }

    if (hasWord(norm, "uptime") || hasSub(norm, "how long") || hasSub(norm, "running") ||
        hasSub(norm, "boot time") || hasSub(norm, "active time")) {
        scores[CMD_GET_UPTIME] += 15;
    }

    if (hasWord(norm, "ble") || hasSub(norm, "bluetooth")) {
        scores[CMD_GET_BLE_STATUS] += 14;
    }

    if (hasWord(norm, "model") || hasSub(norm, "tinyml") || hasSub(norm, "tflite") ||
        hasWord(norm, "arena")) {
        scores[CMD_GET_MODEL_STATUS] += 14;
    }

    if (hasSub(norm, "diagnos") || hasSub(norm, "self test") || hasSub(norm, "selftest") ||
        hasSub(norm, "system check") || hasSub(norm, "health check")) {
        scores[CMD_RUN_DIAGNOSTICS] += 18;
    }

    if (hasWord(norm, "safe") || hasWord(norm, "normal") || hasWord(norm, "normally") ||
        hasWord(norm, "status") || hasWord(norm, "ok") || hasWord(norm, "okay") ||
        hasWord(norm, "fly") || hasWord(norm, "overview") || hasWord(norm, "summary")) {
        scores[CMD_GET_STATUS] += 9;
        if (hasWord(norm, "safe") || hasWord(norm, "normally") || hasWord(norm, "status")) {
            scores[CMD_GET_STATUS] += 4;
        }
    }

    if (hasWord(norm, "help") || hasWord(norm, "commands") || hasSub(norm, "what can you")) {
        scores[CMD_HELP] += 12;
    }

    AssistantCommand best_cmd = CMD_UNKNOWN;
    int best_score = 0;
    for (int c = 1; c <= CMD_HELP; ++c) {
        if (scores[c] > best_score) {
            best_score = scores[c];
            best_cmd = static_cast<AssistantCommand>(c);
        }
    }

    return (best_score >= 9) ? best_cmd : CMD_UNKNOWN;
}

void assistantHandleQuestion(const char* raw_question,
                             bool ble_connected,
                             bool ble_advertising,
                             AssistantResponse* out_response) {
    if (!out_response) {
        return;
    }
    memset(out_response, 0, sizeof(AssistantResponse));

    const uint32_t t0_us = micros();
    const AssistantCommand cmd = assistantParseCommand(raw_question);
    const uint32_t parse_us = static_cast<uint32_t>(micros() - t0_us);

    g_last_parse_time_us        = parse_us;
    out_response->command       = cmd;
    out_response->parse_time_us = parse_us;
    out_response->valid         = true;

    const BlackBoxState& st     = blackboxGetState();
    const SensorSnapshot& snap  = st.latest_sensors;
    const AiInferenceResult& ai = st.latest_ai;
    const AiModelInfo& model    = aiInferenceGetModelInfo();
    const char* mode_tag        = snap.simulated_mode ? " (simulated)" : "";

    char* ans = out_response->answer;
    const size_t cap = sizeof(out_response->answer);

    switch (cmd) {
        case CMD_GET_TEMPERATURE: {
            if (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) {
                snprintf(ans, cap, "Current temperature is %.1f C%s.",
                         snap.temperature_c, mode_tag);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Temperature reading unavailable (MAX6675 error: %s).",
                         sensorErrorToString(snap.temp_err));
            }
            break;
        }

        case CMD_GET_VIBRATION: {
            if (snap.valid_flags & SENSOR_FLAG_VIB_VALID) {
                snprintf(ans, cap, "Current vibration is %.3f g (accel mag %.2f g)%s.",
                         snap.vibration_g, snap.accel_mag_g, mode_tag);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Vibration reading unavailable (MPU6050 error: %s).",
                         sensorErrorToString(snap.vib_err));
            }
            break;
        }

        case CMD_GET_VOLTAGE: {
            if (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) {
                snprintf(ans, cap, "Current battery voltage is %.2f V%s.",
                         snap.voltage_v, mode_tag);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Voltage reading unavailable (INA219 error: %s).",
                         sensorErrorToString(snap.volt_err));
            }
            break;
        }

        case CMD_GET_CURRENT: {
            if (snap.valid_flags & SENSOR_FLAG_CURR_VALID) {
                snprintf(ans, cap, "Current draw is %.2f A%s.",
                         snap.current_a, mode_tag);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Current reading unavailable (INA219 error: %s).",
                         sensorErrorToString(snap.curr_err));
            }
            break;
        }

        case CMD_GET_STATUS: {
            char t_str[12], vb_str[12], v_str[12], mse_str[16];
            formatFloatOrNA(snap.temperature_c, (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) != 0, 1, t_str, sizeof(t_str));
            formatFloatOrNA(snap.vibration_g,   (snap.valid_flags & SENSOR_FLAG_VIB_VALID)  != 0, 3, vb_str, sizeof(vb_str));
            formatFloatOrNA(snap.voltage_v,     (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) != 0, 2, v_str, sizeof(v_str));
            formatFloatOrNA(ai.mse, ai.valid, 6, mse_str, sizeof(mse_str));

            if (st.operating_status == SYS_STATUS_NORMAL) {
                snprintf(ans, cap,
                         "Status: NORMAL%s. T=%s C, Vib=%s g, V=%s V, MSE=%s (limit %.6f). "
                         "Note: NORMAL AI output alone does not guarantee physical safety.",
                         mode_tag, t_str, vb_str, v_str, mse_str, st.frozen_threshold);
            } else if (st.operating_status == SYS_STATUS_ANOMALY ||
                       st.operating_status == SYS_STATUS_ANOMALY_PENDING) {
                snprintf(ans, cap,
                         "Status: %s%s. T=%s C, Vib=%s g, V=%s V, MSE=%s > %.6f. "
                         "Primary error feature: %s. Inspect hardware before operating.",
                         blackboxSystemStatusToString(st.operating_status),
                         mode_tag, t_str, vb_str, v_str, mse_str, st.frozen_threshold,
                         aiFeatureIndexToName(ai.primary_error_feature));
            } else {
                snprintf(ans, cap,
                         "Status: %s%s. T=%s C, Vib=%s g, V=%s V. Monitoring interrupted; AI inference paused.",
                         blackboxSystemStatusToString(st.operating_status),
                         mode_tag, t_str, vb_str, v_str);
            }
            break;
        }

        case CMD_GET_AI_STATUS: {
            if (!model.initialized) {
                out_response->valid = false;
                snprintf(ans, cap, "AI engine not initialized (error: %s).",
                         aiInitErrorToString(model.init_error));
            } else if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap, "AI classification: %s. Inference skipped or failed; no valid MSE.",
                         aiClassificationToString(ai.classification));
            } else {
                snprintf(ans, cap,
                         "AI classification: %s (alert: %s). MSE=%.6f, threshold=%.6f, inference=%lu us.",
                         aiClassificationToString(ai.classification),
                         aiAlertStateToString(ai.alert_state),
                         ai.mse, ai.threshold,
                         static_cast<unsigned long>(ai.inference_time_us));
            }
            break;
        }

        case CMD_GET_THRESHOLD: {
            snprintf(ans, cap, "Frozen anomaly MSE threshold is %.6f (normalized feature space).",
                     st.frozen_threshold);
            break;
        }

        case CMD_EXPLAIN_LAST_ANOMALY: {
            if (st.operating_status == SYS_STATUS_SENSOR_FAULT ||
                st.operating_status == SYS_STATUS_AI_FAULT) {
                if (st.has_last_anomaly) {
                    char up_str[24];
                    blackboxFormatUptime(st.last_anomaly.uptime_ms, up_str, sizeof(up_str));
                    snprintf(ans, cap,
                             "Monitoring interrupted by %s (AI paused; recovery not confirmed). "
                             "Prior anomaly at %s: MSE %.6f > %.6f (T=%.1f C, Vib=%.3f g, V=%.2f V; primary: %s).",
                             blackboxSystemStatusToString(st.operating_status),
                             up_str, st.last_anomaly.mse, st.frozen_threshold,
                             st.last_anomaly.temperature_c, st.last_anomaly.vibration_g,
                             st.last_anomaly.voltage_v,
                             aiFeatureIndexToName(st.last_anomaly.primary_error_feature));
                } else {
                    snprintf(ans, cap,
                             "Monitoring interrupted by %s (AI paused). No prior AI anomaly recorded.",
                             blackboxSystemStatusToString(st.operating_status));
                }
            } else if (ai.valid && ai.raw_anomaly) {
                snprintf(ans, cap,
                         "Active %s: MSE %.6f exceeded %.6f. Measured T=%.1f C, Vib=%.3f g, V=%.2f V; "
                         "largest reconstruction error is %s. Exact physical cause cannot be determined from these readings alone.",
                         (st.operating_status == SYS_STATUS_ANOMALY) ? "confirmed anomaly" : "pending anomaly",
                         ai.mse, ai.threshold,
                         snap.temperature_c, snap.vibration_g, snap.voltage_v,
                         aiFeatureIndexToName(ai.primary_error_feature));
            } else if (st.has_last_anomaly) {
                char up_str[24];
                blackboxFormatUptime(st.last_anomaly.uptime_ms, up_str, sizeof(up_str));
                snprintf(ans, cap,
                         "Current AI status is NORMAL. Last anomaly at %s: MSE %.6f > %.6f "
                         "(T=%.1f C, Vib=%.3f g, V=%.2f V; primary: %s). Exact physical cause is unknown from sensors alone.",
                         up_str, st.last_anomaly.mse, st.frozen_threshold,
                         st.last_anomaly.temperature_c, st.last_anomaly.vibration_g,
                         st.last_anomaly.voltage_v,
                         aiFeatureIndexToName(st.last_anomaly.primary_error_feature));
            } else {
                snprintf(ans, cap,
                         "No anomaly has been detected since boot (current status: %s).",
                         blackboxSystemStatusToString(st.operating_status));
            }
            break;
        }

        case CMD_GET_LAST_ANOMALY: {
            BlackBoxEvent evt;
            if (blackboxGetLastAnomaly(&evt)) {
                char up_str[24];
                blackboxFormatUptime(evt.uptime_ms, up_str, sizeof(up_str));
                snprintf(ans, cap,
                         "Last anomaly (#%lu at %s): MSE=%.6f, T=%.1f C, Vib=%.3f g, V=%.2f V, primary=%s.",
                         static_cast<unsigned long>(evt.seq_id), up_str,
                         evt.mse, evt.temperature_c, evt.vibration_g, evt.voltage_v,
                         aiFeatureIndexToName(evt.primary_error_feature));
            } else {
                snprintf(ans, cap, "No anomalies recorded in RAM history since boot.");
            }
            break;
        }

        case CMD_GET_ANOMALY_COUNT: {
            snprintf(ans, cap,
                     "Total confirmed anomaly episodes: %lu (%lu anomalous frames across %lu valid inferences; RAM-only).",
                     static_cast<unsigned long>(st.total_anomaly_count),
                     static_cast<unsigned long>(st.total_anomaly_frames),
                     static_cast<unsigned long>(st.total_inference_count));
            break;
        }

        case CMD_GET_RECENT_EVENTS: {
            BlackBoxEvent evt;
            if (blackboxGetRecentEvent(0, &evt)) {
                char up_str[24];
                blackboxFormatUptime(evt.uptime_ms, up_str, sizeof(up_str));
                snprintf(ans, cap,
                         "History: %u/%u events in RAM. Latest #%lu: %s at %s (AI=%s, flags=0x%02X).",
                         static_cast<unsigned int>(blackboxGetEventCount()),
                         static_cast<unsigned int>(blackboxGetEventCapacity()),
                         static_cast<unsigned long>(evt.seq_id),
                         blackboxEventTypeToString(evt.type),
                         up_str,
                         aiClassificationToString(evt.ai_class),
                         evt.sensor_valid_flags);
            } else {
                snprintf(ans, cap, "No events recorded yet.");
            }
            break;
        }

        case CMD_GET_SENSOR_HEALTH: {
            const bool all_req_ok = validateSensorData(snap);
            snprintf(ans, cap,
                     "Sensors (%s%s): Temp=%s, Vib=%s, Volt=%s, Curr=%s. Fault episodes: %lu.",
                     all_req_ok ? "REQUIRED_OK" : "FAULT",
                     mode_tag,
                     sensorErrorToString(snap.temp_err),
                     sensorErrorToString(snap.vib_err),
                     sensorErrorToString(snap.volt_err),
                     sensorErrorToString(snap.curr_err),
                     static_cast<unsigned long>(st.total_sensor_fault_count));
            break;
        }

        case CMD_GET_UPTIME: {
            char up_str[24];
            blackboxFormatUptime(blackboxGetUptimeMs(), up_str, sizeof(up_str));
            snprintf(ans, cap, "System uptime is %s (no RTC; uptime clock since boot).", up_str);
            break;
        }

        case CMD_GET_BLE_STATUS: {
            if (ble_connected) {
                snprintf(ans, cap, "BLE device %s is CONNECTED.", BLE_DEVICE_NAME);
            } else if (ble_advertising) {
                snprintf(ans, cap, "BLE device %s is DISCONNECTED (advertising).", BLE_DEVICE_NAME);
            } else {
                snprintf(ans, cap, "BLE device %s is DISCONNECTED (not advertising).", BLE_DEVICE_NAME);
            }
            break;
        }

        case CMD_GET_MODEL_STATUS: {
            if (model.initialized) {
                snprintf(ans, cap,
                         "Model loaded (%lu B, %s->%s, arena %u/%u B, threshold %.6f).",
                         static_cast<unsigned long>(model.model_size_bytes),
                         aiTensorTypeToString(model.input_type),
                         aiTensorTypeToString(model.output_type),
                         static_cast<unsigned int>(model.arena_used_bytes),
                         static_cast<unsigned int>(model.arena_total_bytes),
                         model.threshold);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Model FAILED to initialize: %s.",
                         aiInitErrorToString(model.init_error));
            }
            break;
        }

        case CMD_RUN_DIAGNOSTICS: {
            char up_str[24];
            blackboxFormatUptime(blackboxGetUptimeMs(), up_str, sizeof(up_str));
            const char* ble_tag = ble_connected ? "CONN" : (ble_advertising ? "DISC_ADV" : "DISC");
            snprintf(ans, cap,
                     "Diag: Status=%s, Sensors=%s, Model=%s, Arena=%u/%u B, Heap=%lu B (min %lu B), "
                     "Inf=%lu us, Anom=%lu, Faults=%lu, BLE=%s, Up=%s.",
                     blackboxSystemStatusToString(st.operating_status),
                     validateSensorData(snap) ? "OK" : "FAULT",
                     model.initialized ? "OK" : aiInitErrorToString(model.init_error),
                     static_cast<unsigned int>(model.arena_used_bytes),
                     static_cast<unsigned int>(model.arena_total_bytes),
                     static_cast<unsigned long>(ESP.getFreeHeap()),
                     static_cast<unsigned long>(ESP.getMinFreeHeap()),
                     static_cast<unsigned long>(ai.inference_time_us),
                     static_cast<unsigned long>(st.total_anomaly_count),
                     static_cast<unsigned long>(st.total_sensor_fault_count),
                     ble_tag,
                     up_str);
            break;
        }

        case CMD_HELP: {
            snprintf(ans, cap,
                     "Supported offline topics: temperature, vibration, voltage, current, status, "
                     "AI score/threshold, explain anomaly, last anomaly, anomaly count, recent events, "
                     "sensor health, uptime, diagnostics.");
            break;
        }

        case CMD_UNKNOWN:
        default: {
            out_response->valid = false;
            snprintf(ans, cap,
                     "Unsupported or ambiguous question. Ask about temperature, vibration, voltage, "
                     "current, status, AI threshold, anomaly explanation, sensor health, uptime, or diagnostics.");
            break;
        }
    }
}

const char* assistantCommandToString(AssistantCommand cmd) {
    switch (cmd) {
        case CMD_GET_TEMPERATURE:      return "GET_TEMPERATURE";
        case CMD_GET_VIBRATION:        return "GET_VIBRATION";
        case CMD_GET_VOLTAGE:          return "GET_VOLTAGE";
        case CMD_GET_CURRENT:          return "GET_CURRENT";
        case CMD_GET_STATUS:           return "GET_STATUS";
        case CMD_GET_AI_STATUS:        return "GET_AI_STATUS";
        case CMD_GET_THRESHOLD:        return "GET_THRESHOLD";
        case CMD_EXPLAIN_LAST_ANOMALY: return "EXPLAIN_LAST_ANOMALY";
        case CMD_GET_LAST_ANOMALY:     return "GET_LAST_ANOMALY";
        case CMD_GET_ANOMALY_COUNT:    return "GET_ANOMALY_COUNT";
        case CMD_GET_RECENT_EVENTS:    return "GET_RECENT_EVENTS";
        case CMD_GET_SENSOR_HEALTH:    return "GET_SENSOR_HEALTH";
        case CMD_GET_UPTIME:           return "GET_UPTIME";
        case CMD_GET_BLE_STATUS:       return "GET_BLE_STATUS";
        case CMD_GET_MODEL_STATUS:     return "GET_MODEL_STATUS";
        case CMD_RUN_DIAGNOSTICS:      return "RUN_DIAGNOSTICS";
        case CMD_HELP:                 return "HELP";
        default:                       return "UNKNOWN";
    }
}

uint32_t assistantGetLastParseTimeUs() {
    return g_last_parse_time_us;
}