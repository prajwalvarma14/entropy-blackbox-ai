#include "assistant_engine.h"

#include <Arduino.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "sensor_manager.h"
#include "ai_inference.h"
#include "ai_confidence.h"
#include "ai_trend.h"
#include "ai_watchdog.h"
#include "blackbox_manager.h"

namespace {

uint32_t g_last_parse_time_us = 0;

void normalizeQuestion(const char* src, char* dst, size_t dst_size) {
    if (!dst || dst_size < 4) return;
    size_t pos = 0;
    dst[pos++]      = ' ';
    bool prev_space = true;

    if (src) {
        for (size_t i = 0; src[i] != '\0' && pos < dst_size - 2; ++i) {
            const unsigned char ch = static_cast<unsigned char>(src[i]);
            if (isalnum(ch)) {
                dst[pos++]  = static_cast<char>(tolower(ch));
                prev_space  = false;
            } else if (!prev_space) {
                dst[pos++]  = ' ';
                prev_space  = true;
            }
        }
    }
    if (!prev_space && pos < dst_size - 1) dst[pos++] = ' ';
    dst[pos] = '\0';
}

inline bool hasSub(const char* norm, const char* pat) {
    return (strstr(norm, pat) != nullptr);
}

bool hasWord(const char* norm, const char* word) {
    char padded[32];
    const int n = snprintf(padded, sizeof(padded), " %s ", word);
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(padded)) return false;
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

// ============================================================================
// COMMAND PARSER
// ============================================================================

AssistantCommand assistantParseCommand(const char* raw_question) {
    char norm[ASSISTANT_MAX_QUESTION_LEN + 4];
    normalizeQuestion(raw_question, norm, sizeof(norm));
    if (strlen(norm) <= 2) return CMD_UNKNOWN;

    int scores[CMD_HELP + 1];
    memset(scores, 0, sizeof(scores));

    // --- Sensor Readings ---
    if (hasSub(norm, "temp") || hasWord(norm, "hot") || hasWord(norm, "heat") ||
        hasSub(norm, "thermocouple") || hasSub(norm, "thermal") || hasSub(norm, "celsius")) {
        scores[CMD_GET_TEMPERATURE] += 10;
    }

    if (hasSub(norm, "vibrat") || hasSub(norm, "shake") || hasSub(norm, "accel") ||
        hasWord(norm, "mpu") || hasWord(norm, "mpu6050") || hasWord(norm, "imu") ||
        hasWord(norm, "rms")) {
        scores[CMD_GET_VIBRATION] += 10;
    }

    // Accel mag is specifically requested
    if ((hasSub(norm, "accel") && hasSub(norm, "mag")) ||
        hasSub(norm, "acceleration magnitude") || hasSub(norm, "total accel")) {
        scores[CMD_GET_ACCEL_MAG] += 15;
    }

    if (hasSub(norm, "volt") || hasWord(norm, "battery") || hasWord(norm, "batt") ||
        hasWord(norm, "lipo")) {
        scores[CMD_GET_VOLTAGE] += 10;
    }

    // Power before current to avoid "power" matching current draw
    if (hasWord(norm, "power") || hasWord(norm, "watt") || hasWord(norm, "watts") ||
        hasWord(norm, "pw") || hasSub(norm, "power consumption")) {
        scores[CMD_GET_POWER] += 14;
    }

    const bool has_amp_word = hasWord(norm, "amp") || hasWord(norm, "amps");
    const bool current_modifier_only =
        hasSub(norm, "temp") || hasSub(norm, "vibrat") || hasSub(norm, "volt") ||
        hasSub(norm, "anomal") || hasSub(norm, "fault") || hasSub(norm, "diagnos") ||
        hasSub(norm, "threshold") || hasWord(norm, "status") || hasWord(norm, "score") ||
        hasWord(norm, "mse") || hasWord(norm, "uptime") || hasWord(norm, "model") ||
        hasWord(norm, "ble") || hasWord(norm, "event") || hasWord(norm, "history") ||
        hasWord(norm, "trend") || hasWord(norm, "confidence") || hasWord(norm, "grade");

    if (hasWord(norm, "current") || has_amp_word || hasWord(norm, "draw") ||
        hasWord(norm, "consumption") || hasWord(norm, "ina219")) {
        if (!current_modifier_only) scores[CMD_GET_CURRENT] += 10;
        if (has_amp_word || hasWord(norm, "draw")) scores[CMD_GET_CURRENT] += 12;
    }

    // --- AI & Anomaly ---
    if (hasSub(norm, "threshold") || hasWord(norm, "cutoff") || hasSub(norm, "mse limit")) {
        scores[CMD_GET_THRESHOLD] += 16;
    }

    if (hasWord(norm, "mse") || hasWord(norm, "score") || hasSub(norm, "reconstruct") ||
        hasSub(norm, "classification") || hasSub(norm, "inference")) {
        scores[CMD_GET_AI_STATUS] += 11;
    }

    // Confidence
    if (hasSub(norm, "confidence") || hasSub(norm, "certain") || hasSub(norm, "sure") ||
        hasSub(norm, "how confident") || hasSub(norm, "how sure")) {
        scores[CMD_GET_CONFIDENCE] += 18;
    }

    // Severity
    if (hasWord(norm, "severity") || hasSub(norm, "severity score") ||
        hasSub(norm, "how serious") || hasSub(norm, "how bad") || hasSub(norm, "how severe")) {
        scores[CMD_GET_SEVERITY] += 18;
    }

    // Grade
    if (hasWord(norm, "grade") || hasSub(norm, "anomaly grade") ||
        hasSub(norm, "anomaly level") || hasSub(norm, "risk level")) {
        scores[CMD_GET_GRADE] += 18;
    }

    // Trend
    if (hasWord(norm, "trend") || hasSub(norm, "rising") || hasSub(norm, "getting worse") ||
        hasSub(norm, "increasing") || hasSub(norm, "drifting") || hasSub(norm, "rate of change")) {
        scores[CMD_GET_TREND] += 18;
    }

    // Feature errors / contributions
    if ((hasSub(norm, "feature") || hasSub(norm, "contribut") || hasSub(norm, "breakdown")) &&
        (hasSub(norm, "error") || hasSub(norm, "fault") || hasSub(norm, "anomal") ||
         hasSub(norm, "which sensor") || hasSub(norm, "cause"))) {
        scores[CMD_GET_FEATURE_ERRORS] += 20;
    }

    // Out of range
    if (hasSub(norm, "out of range") || hasSub(norm, "out of bounds") ||
        hasSub(norm, "outside") || (hasSub(norm, "range") && hasSub(norm, "sensor"))) {
        scores[CMD_GET_OUT_OF_RANGE] += 18;
    }

    // Explain anomaly
    if ((hasWord(norm, "why") || hasSub(norm, "explain") || hasWord(norm, "reason") ||
         hasWord(norm, "cause") || hasSub(norm, "what caused")) &&
        (hasSub(norm, "anomal") || hasWord(norm, "alert") || hasWord(norm, "problem") ||
         hasWord(norm, "fault") || hasWord(norm, "warning") || hasWord(norm, "detect"))) {
        scores[CMD_EXPLAIN_LAST_ANOMALY] += 20;
    }

    // Anomaly count
    if ((hasSub(norm, "how many") || hasWord(norm, "count") || hasWord(norm, "total") ||
         hasWord(norm, "number")) &&
        (hasSub(norm, "anomal") || hasWord(norm, "alert") || hasWord(norm, "problem"))) {
        scores[CMD_GET_ANOMALY_COUNT] += 18;
    }

    // Last anomaly
    if ((hasWord(norm, "last") || hasWord(norm, "latest") || hasWord(norm, "previous") ||
         hasWord(norm, "recent")) &&
        (hasSub(norm, "anomal") || hasWord(norm, "problem") || hasWord(norm, "alert") ||
         hasWord(norm, "issue"))) {
        scores[CMD_GET_LAST_ANOMALY] += 15;
    }

    // Event history
    if (hasWord(norm, "event") || hasWord(norm, "events") || hasWord(norm, "history") ||
        hasWord(norm, "log") || hasWord(norm, "logs") || hasSub(norm, "black box") ||
        hasSub(norm, "blackbox")) {
        scores[CMD_GET_RECENT_EVENTS] += 13;
        if (hasWord(norm, "recent") || hasWord(norm, "latest") || hasWord(norm, "last")) {
            scores[CMD_GET_RECENT_EVENTS] += 4;
        }
    }

    // Sensor health
    if (hasSub(norm, "sensor") || hasSub(norm, "hardware") || hasSub(norm, "disconnect") ||
        hasSub(norm, "failure") || hasSub(norm, "fault")) {
        if (hasWord(norm, "working") || hasWord(norm, "health") || hasWord(norm, "ok") ||
            hasWord(norm, "connected") || hasSub(norm, "sensor")) {
            scores[CMD_GET_SENSOR_HEALTH] += 14;
        }
    }

    // Uptime
    if (hasWord(norm, "uptime") || hasSub(norm, "how long") || hasSub(norm, "running") ||
        hasSub(norm, "boot time") || hasSub(norm, "active time")) {
        scores[CMD_GET_UPTIME] += 15;
    }

    // Boot count
    if ((hasSub(norm, "boot") && (hasWord(norm, "count") || hasWord(norm, "number") ||
         hasWord(norm, "times") || hasWord(norm, "how many"))) ||
        hasSub(norm, "how many times started") || hasSub(norm, "restart")) {
        scores[CMD_GET_BOOT_COUNT] += 16;
    }

    // BLE
    if (hasWord(norm, "ble") || hasSub(norm, "bluetooth")) {
        scores[CMD_GET_BLE_STATUS] += 16;
    }

    // Model
    if (hasWord(norm, "model") || hasSub(norm, "tinyml") || hasSub(norm, "tflite") ||
        hasWord(norm, "arena") || hasSub(norm, "neural")) {
        scores[CMD_GET_MODEL_STATUS] += 16;
    }

    // Diagnostics
    if (hasSub(norm, "diagnos") || hasSub(norm, "self test") || hasSub(norm, "selftest") ||
        hasSub(norm, "system check") || hasSub(norm, "health check")) {
        scores[CMD_RUN_DIAGNOSTICS] += 18;
    }

    // Status / overview
    if (hasWord(norm, "safe") || hasWord(norm, "normal") || hasWord(norm, "normally") ||
        hasWord(norm, "status") || hasWord(norm, "ok") || hasWord(norm, "okay") ||
        hasWord(norm, "overview") || hasWord(norm, "summary")) {
        scores[CMD_GET_STATUS] += 9;
        if (hasWord(norm, "safe") || hasWord(norm, "normally") || hasWord(norm, "status")) {
            scores[CMD_GET_STATUS] += 4;
        }
    }

    // Calibration
    if (hasSub(norm, "calibrat")) {
        if (hasWord(norm, "start") || hasWord(norm, "begin") || hasWord(norm, "run") ||
            hasWord(norm, "do") || hasSub(norm, "start calibr")) {
            scores[CMD_START_CALIBRATION] += 22;
        } else if (hasWord(norm, "abort") || hasWord(norm, "stop") || hasWord(norm, "cancel")) {
            scores[CMD_ABORT_CALIBRATION] += 22;
        } else {
            scores[CMD_GET_CALIBRATION_STATUS] += 18;
        }
    }

    // Help
    if (hasWord(norm, "help") || hasWord(norm, "commands") || hasSub(norm, "what can you") ||
        hasSub(norm, "what do you know")) {
        scores[CMD_HELP] += 12;
    }

    // =========================================================
    // CAR-DOMAIN KEYWORD SCORING
    // =========================================================

    // "Is it safe to drive?" / "can I drive?" / "is it ok to drive?"
    if ((hasWord(norm, "safe") || hasWord(norm, "okay") || hasWord(norm, "ok") ||
         hasSub(norm, "can i") || hasSub(norm, "should i")) &&
        (hasWord(norm, "drive") || hasWord(norm, "driving") || hasWord(norm, "go") ||
         hasSub(norm, "on road") || hasSub(norm, "continue"))) {
        scores[CMD_CAR_IS_IT_SAFE_TO_DRIVE] += 25;
    }

    // "What is wrong?" / "what's the problem?" / "what error?" / "what's giving error?"
    if ((hasWord(norm, "what") || hasSub(norm, "whats")) &&
        (hasWord(norm, "wrong") || hasWord(norm, "error") || hasWord(norm, "problem") ||
         hasWord(norm, "issue") || hasWord(norm, "broken") || hasSub(norm, "giving error") ||
         hasWord(norm, "fault") || hasSub(norm, "not right") || hasSub(norm, "going on"))) {
        scores[CMD_CAR_WHAT_IS_WRONG] += 25;
    }
    // Also match "find the error", "detect the problem"
    if ((hasSub(norm, "find") || hasSub(norm, "detect") || hasSub(norm, "identify") ||
         hasSub(norm, "tell me") || hasSub(norm, "show me")) &&
        (hasWord(norm, "error") || hasWord(norm, "fault") || hasWord(norm, "problem") ||
         hasWord(norm, "issue"))) {
        scores[CMD_CAR_WHAT_IS_WRONG] += 20;
    }

    // "How to fix?" / "how can I fix?" / "repair?" / "solve?" / "what should I do?"
    if ((hasSub(norm, "how") || hasSub(norm, "fix") || hasSub(norm, "repair") ||
         hasSub(norm, "solve") || hasSub(norm, "resolve") || hasSub(norm, "correct") ||
         hasSub(norm, "what should i do") || hasSub(norm, "what to do") ||
         hasSub(norm, "how do i") || hasSub(norm, "how can i")) &&
        (hasSub(norm, "fix") || hasSub(norm, "repair") || hasSub(norm, "solve") ||
         hasWord(norm, "this") || hasWord(norm, "it") || hasWord(norm, "problem") ||
         hasWord(norm, "error") || hasWord(norm, "issue") || hasWord(norm, "fault"))) {
        scores[CMD_CAR_HOW_TO_FIX] += 24;
    }

    // "Engine temperature" / "overheating" / "coolant" / "my car is hot"
    if (hasSub(norm, "engine") || hasSub(norm, "coolant") || hasSub(norm, "overheat") ||
        hasSub(norm, "radiator") || (hasWord(norm, "car") && hasWord(norm, "hot")) ||
        hasSub(norm, "engine temp") || hasSub(norm, "engine heat")) {
        scores[CMD_CAR_ENGINE_TEMP] += 22;
    }

    // "Battery" / "12v" / "dead battery" / "battery low" / "won't start"
    if (hasSub(norm, "battery") || hasSub(norm, "12v") || hasSub(norm, "12 v") ||
        hasSub(norm, "batt") || hasSub(norm, "won t start") || hasSub(norm, "wont start") ||
        hasSub(norm, "dead battery") || hasSub(norm, "battery low") ||
        (hasWord(norm, "car") && hasSub(norm, "volt"))) {
        scores[CMD_CAR_BATTERY] += 22;
    }

    // "Vibration" / "shaking" / "rough" / "rattling" / "bumpy"
    if ((hasSub(norm, "vibrat") || hasSub(norm, "shak") || hasSub(norm, "rough") ||
         hasSub(norm, "rattl") || hasSub(norm, "bumpy") || hasSub(norm, "judder") ||
         hasSub(norm, "steering wheel") || hasSub(norm, "wheel vibrat")) &&
        (hasWord(norm, "car") || hasWord(norm, "engine") || hasWord(norm, "wheel") ||
         hasWord(norm, "drive") || hasWord(norm, "vehicle") || hasWord(norm, "ride") ||
         hasWord(norm, "road"))) {
        scores[CMD_CAR_VIBRATION] += 22;
    }
    // Plain "why is it vibrating" / "vibration problem"
    if (hasSub(norm, "vibrat") &&
        (hasWord(norm, "why") || hasWord(norm, "cause") || hasWord(norm, "problem") ||
         hasWord(norm, "issue"))) {
        scores[CMD_CAR_VIBRATION] += 15;
    }

    // "Electrical" / "alternator" / "charging" / "power problem"
    if (hasSub(norm, "electric") || hasSub(norm, "alternator") || hasSub(norm, "charg") ||
        hasSub(norm, "fuse") || hasSub(norm, "short circuit") || hasSub(norm, "wiring") ||
        (hasWord(norm, "power") && hasWord(norm, "car")) ||
        (hasSub(norm, "current") && hasWord(norm, "car"))) {
        scores[CMD_CAR_ELECTRICAL] += 22;
    }

    // "Fault history" / "past errors" / "previous faults" / "event log" (car context)
    if ((hasSub(norm, "fault") || hasSub(norm, "error") || hasSub(norm, "past") ||
         hasSub(norm, "previous") || hasSub(norm, "history") || hasSub(norm, "log")) &&
        (hasWord(norm, "car") || hasSub(norm, "fault history") || hasSub(norm, "past errors") ||
         hasSub(norm, "past fault") || hasSub(norm, "error log") || hasSub(norm, "dtc") ||
         hasSub(norm, "trouble code"))) {
        scores[CMD_CAR_FAULT_HISTORY] += 22;
    }

    // "How urgent?" / "should I stop?" / "is it serious?" / "do I need to pull over?"
    if (hasSub(norm, "urgent") || hasSub(norm, "pull over") || hasSub(norm, "stop now") ||
        hasSub(norm, "stop immediately") || hasSub(norm, "how serious") ||
        hasSub(norm, "do i need to stop") || hasSub(norm, "should i stop") ||
        hasSub(norm, "how dangerous") || hasSub(norm, "how critical") ||
        hasSub(norm, "need to stop") || hasSub(norm, "keep driving")) {
        scores[CMD_CAR_URGENCY] += 24;
    }

    // "Full car report" / "give me a report" / "car summary" / "vehicle report"
    if ((hasSub(norm, "full") || hasSub(norm, "complete") || hasSub(norm, "all") ||
         hasSub(norm, "vehicle") || hasWord(norm, "car") || hasSub(norm, "give me")) &&
        (hasSub(norm, "report") || hasSub(norm, "summary") || hasSub(norm, "overview") ||
         hasSub(norm, "checkup") || hasSub(norm, "check up") || hasSub(norm, "inspection"))) {
        scores[CMD_CAR_FULL_REPORT] += 24;
    }

    // "Watchdog status" / "is AI healthy?" / "ai watchdog"
    if (hasSub(norm, "watchdog") || hasSub(norm, "ai health") || hasSub(norm, "ai healthy") ||
        (hasSub(norm, "ai") && (hasSub(norm, "fault") || hasSub(norm, "stuck") || hasSub(norm, "frozen")))) {
        scores[CMD_GET_WATCHDOG_STATUS] += 22;
    }

    // "Sensor fusion" / "compound fault" / "combined fault" / "multiple sensors"
    if (hasSub(norm, "fusion") || hasSub(norm, "compound") || hasSub(norm, "combined fault") ||
        hasSub(norm, "multiple sensor") || hasSub(norm, "coupling") ||
        (hasSub(norm, "temp") && hasSub(norm, "vibrat") && hasSub(norm, "togeth")) ||
        (hasSub(norm, "battery") && hasSub(norm, "current") && hasSub(norm, "togeth"))) {
        scores[CMD_GET_FUSION_STATE] += 22;
    }

    AssistantCommand best_cmd = CMD_UNKNOWN;
    int best_score = 0;
    for (int c = 1; c <= static_cast<int>(CMD_HELP); ++c) {
        if (scores[c] > best_score) {
            best_score = scores[c];
            best_cmd   = static_cast<AssistantCommand>(c);
        }
    }

    return (best_score >= 9) ? best_cmd : CMD_UNKNOWN;
}

// ============================================================================
// QUESTION HANDLER
// ============================================================================

void assistantHandleQuestion(const char* raw_question,
                              bool ble_connected,
                              bool ble_advertising,
                              AssistantResponse* out_response) {
    if (!out_response) return;
    memset(out_response, 0, sizeof(AssistantResponse));

    const uint32_t t0_us   = micros();
    const AssistantCommand cmd = assistantParseCommand(raw_question);
    const uint32_t parse_us    = static_cast<uint32_t>(micros() - t0_us);

    g_last_parse_time_us        = parse_us;
    out_response->command       = cmd;
    out_response->parse_time_us = parse_us;
    out_response->valid         = true;

    const BlackBoxState&     st    = blackboxGetState();
    const SensorSnapshot&    snap  = st.latest_sensors;
    const AiInferenceResult& ai    = st.latest_ai;
    const AiModelInfo&       model = aiInferenceGetModelInfo();
    const TrendReport&       trend = aiTrendGetLastReport();
    const char* mode_tag           = snap.simulated_mode ? " (sim)" : "";

    char* ans       = out_response->answer;
    const size_t cap = sizeof(out_response->answer);

    switch (cmd) {

        case CMD_GET_TEMPERATURE: {
            if (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) {
                snprintf(ans, cap, "Temperature: %.1f C%s. Rate: %+.2f C/s.",
                         snap.temperature_c, mode_tag, snap.temp_rate_c_s);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Temperature unavailable (%s).",
                         sensorErrorToString(snap.temp_err));
            }
            break;
        }

        case CMD_GET_VIBRATION: {
            if (snap.valid_flags & SENSOR_FLAG_VIB_VALID) {
                snprintf(ans, cap, "Vibration: %.3f g RMS, accel mag %.3f g%s.",
                         snap.vibration_g, snap.accel_mag_g, mode_tag);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Vibration unavailable (%s).",
                         sensorErrorToString(snap.vib_err));
            }
            break;
        }

        case CMD_GET_ACCEL_MAG: {
            if (snap.valid_flags & SENSOR_FLAG_ACCEL_VALID) {
                snprintf(ans, cap, "Acceleration magnitude: %.3f g (norm: %.4f)%s.",
                         snap.accel_mag_g,
                         ai.valid ? ai.input_norm[2] : NAN,
                         mode_tag);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Accel magnitude unavailable (%s).",
                         sensorErrorToString(snap.accel_err));
            }
            break;
        }

        case CMD_GET_VOLTAGE: {
            if (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) {
                snprintf(ans, cap, "Voltage: %.2f V (rate: %+.3f V/s)%s.",
                         snap.voltage_v, snap.volt_rate_v_s, mode_tag);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Voltage unavailable (%s).",
                         sensorErrorToString(snap.volt_err));
            }
            break;
        }

        case CMD_GET_CURRENT: {
            if (snap.valid_flags & SENSOR_FLAG_CURR_VALID) {
                snprintf(ans, cap, "Current: %.2f A%s.", snap.current_a, mode_tag);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Current unavailable (%s).",
                         sensorErrorToString(snap.curr_err));
            }
            break;
        }

        case CMD_GET_POWER: {
            const bool pwr_ok = (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) &&
                                (snap.valid_flags & SENSOR_FLAG_CURR_VALID);
            if (pwr_ok) {
                snprintf(ans, cap, "Power: %.2f W (%.2f V x %.2f A)%s.",
                         snap.power_w, snap.voltage_v, snap.current_a, mode_tag);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Power unavailable (voltage=%s, current=%s).",
                         sensorErrorToString(snap.volt_err),
                         sensorErrorToString(snap.curr_err));
            }
            break;
        }

        case CMD_GET_STATUS: {
            char t_str[12], vb_str[12], v_str[12], a_str[12], mse_str[16];
            formatFloatOrNA(snap.temperature_c, (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) != 0, 1, t_str, sizeof(t_str));
            formatFloatOrNA(snap.vibration_g,   (snap.valid_flags & SENSOR_FLAG_VIB_VALID)  != 0, 3, vb_str, sizeof(vb_str));
            formatFloatOrNA(snap.voltage_v,     (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) != 0, 2, v_str, sizeof(v_str));
            formatFloatOrNA(snap.current_a,     (snap.valid_flags & SENSOR_FLAG_CURR_VALID) != 0, 2, a_str, sizeof(a_str));
            formatFloatOrNA(ai.mse, ai.valid, 6, mse_str, sizeof(mse_str));

            if (st.operating_status == SYS_STATUS_NORMAL) {
                snprintf(ans, cap,
                         "NORMAL%s. T=%sC Vib=%sg V=%sV I=%sA MSE=%s (thr=%.6f). Grade=%s Conf=%.2f.",
                         mode_tag, t_str, vb_str, v_str, a_str, mse_str,
                         st.frozen_threshold,
                         aiGradeToString(ai.grade), ai.confidence);
            } else if (st.operating_status == SYS_STATUS_ANOMALY ||
                       st.operating_status == SYS_STATUS_ANOMALY_RISING ||
                       st.operating_status == SYS_STATUS_ANOMALY_PENDING) {
                snprintf(ans, cap,
                         "%s%s. T=%sC Vib=%sg V=%sV I=%sA MSE=%s (%.2fx thr). Grade=%s Score=%.1f/10. Primary=%s. %s",
                         blackboxSystemStatusToString(st.operating_status),
                         mode_tag, t_str, vb_str, v_str, a_str, mse_str,
                         ai.mse_ratio,
                         aiGradeToString(ai.grade), ai.severity_score,
                         aiFeatureIndexToName(ai.primary_error_feature),
                         aiGradeToAction(ai.grade));
            } else {
                snprintf(ans, cap,
                         "%s%s. T=%sC Vib=%sg V=%sV I=%sA. Monitoring interrupted.",
                         blackboxSystemStatusToString(st.operating_status),
                         mode_tag, t_str, vb_str, v_str, a_str);
            }
            break;
        }

        case CMD_GET_AI_STATUS: {
            if (!model.initialized) {
                out_response->valid = false;
                snprintf(ans, cap, "AI not initialized (%s).", aiInitErrorToString(model.init_error));
            } else if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap, "AI: %s — inference skipped or failed.",
                         aiClassificationToString(ai.classification));
            } else {
                snprintf(ans, cap,
                         "AI: %s | Alert: %s | MSE=%.6f (%.2fx) | Grade=%s | Conf=%.2f | Score=%.1f/10 | Inf=%lu us.",
                         aiClassificationToString(ai.classification),
                         aiAlertStateToString(ai.alert_state),
                         ai.mse, ai.mse_ratio,
                         aiGradeToString(ai.grade),
                         ai.confidence,
                         ai.severity_score,
                         static_cast<unsigned long>(ai.inference_time_us));
            }
            break;
        }

        case CMD_GET_THRESHOLD: {
            snprintf(ans, cap, "Anomaly threshold: %.6f (%s). Range: [%.6f, %.6f].",
                     st.frozen_threshold,
                     st.threshold_from_nvs ? "from NVS calibration" : "default compile-time",
                     AI_ANOMALY_THRESHOLD_MIN,
                     AI_ANOMALY_THRESHOLD_MAX);
            break;
        }

        case CMD_GET_CONFIDENCE: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap, "No valid inference result — confidence unavailable.");
            } else {
                snprintf(ans, cap,
                         "AI confidence: %.2f (%.0f%%). %s Classification: %s.",
                         ai.confidence, ai.confidence * 100.0f,
                         ai.raw_anomaly ? "Anomaly confidence." : "Normal confidence.",
                         aiClassificationToString(ai.classification));
            }
            break;
        }

        case CMD_GET_SEVERITY: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap, "No valid inference result — severity unavailable.");
            } else {
                snprintf(ans, cap,
                         "Severity: %.1f/10 (grade: %s, MSE ratio: %.2fx). %s",
                         ai.severity_score,
                         aiGradeToString(ai.grade),
                         ai.mse_ratio,
                         aiGradeToAction(ai.grade));
            }
            break;
        }

        case CMD_GET_GRADE: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap, "No valid inference result — grade unavailable.");
            } else {
                snprintf(ans, cap,
                         "Anomaly grade: %s (MSE=%.6f, %.2fx threshold). %s",
                         aiGradeToString(ai.grade),
                         ai.mse, ai.mse_ratio,
                         aiGradeToAction(ai.grade));
            }
            break;
        }

        case CMD_GET_TREND: {
            const char* trend_str = aiTrendToString(trend.direction);
            snprintf(ans, cap,
                     "MSE trend: %s (slope=%.5f/step, var=%.6f, window=%u). "
                     "ROC spike: %s (last=%.5f). Anomalies in window: %u/%u.",
                     trend_str, trend.mse_slope, trend.mse_variance,
                     static_cast<unsigned int>(trend.window_fill),
                     trend.roc_spike_detected ? "YES" : "no",
                     trend.roc_last,
                     static_cast<unsigned int>(trend.anomaly_count),
                     static_cast<unsigned int>(trend.window_fill));
            break;
        }

        case CMD_GET_FEATURE_ERRORS: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap, "No valid inference — feature error breakdown unavailable.");
            } else {
                snprintf(ans, cap,
                         "Feature errors (sq_err/contrib%%): "
                         "temp=%.5f/%.0f%% vib=%.5f/%.0f%% accel=%.5f/%.0f%% "
                         "volt=%.5f/%.0f%% curr=%.5f/%.0f%%. Primary: %s. Secondary: %s.",
                         ai.feature_sq_err[0], ai.feature_contribution_pct[0],
                         ai.feature_sq_err[1], ai.feature_contribution_pct[1],
                         ai.feature_sq_err[2], ai.feature_contribution_pct[2],
                         ai.feature_sq_err[3], ai.feature_contribution_pct[3],
                         ai.feature_sq_err[4], ai.feature_contribution_pct[4],
                         aiFeatureIndexToName(ai.primary_error_feature),
                         aiFeatureIndexToName(ai.secondary_error_feature));
            }
            break;
        }

        case CMD_GET_OUT_OF_RANGE: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap, "No valid inference — out-of-range info unavailable.");
            } else if (ai.out_of_range_mask == 0) {
                snprintf(ans, cap,
                         "All 5 features are within the training distribution (norm values in [0,1]).");
            } else {
                char oor_buf[160] = "";
                for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
                    if ((ai.out_of_range_mask >> i) & 1) {
                        char entry[32];
                        snprintf(entry, sizeof(entry), "%s(%.3f) ",
                                 aiFeatureIndexToName(static_cast<uint8_t>(i)),
                                 ai.input_norm[i]);
                        strncat(oor_buf, entry, sizeof(oor_buf) - strlen(oor_buf) - 1);
                    }
                }
                snprintf(ans, cap,
                         "Features outside training range: %s— signals driven by real operating conditions beyond simulated training data.",
                         oor_buf);
            }
            break;
        }

        case CMD_EXPLAIN_LAST_ANOMALY: {
            if (st.operating_status == SYS_STATUS_SENSOR_FAULT ||
                st.operating_status == SYS_STATUS_AI_FAULT) {
                if (st.has_last_anomaly) {
                    char up_str[24];
                    blackboxFormatUptime(st.last_anomaly.uptime_ms, up_str, sizeof(up_str));
                    snprintf(ans, cap,
                             "Monitoring interrupted by %s. Prior anomaly at %s: "
                             "MSE=%.6f (%.2fx) grade=%s — primary=%s, secondary=%s. T=%.1fC Vib=%.3fg V=%.2fV.",
                             blackboxSystemStatusToString(st.operating_status), up_str,
                             st.last_anomaly.mse, st.last_anomaly.mse_ratio,
                             aiGradeToString(st.last_anomaly.grade),
                             aiFeatureIndexToName(st.last_anomaly.primary_error_feature),
                             aiFeatureIndexToName(st.last_anomaly.secondary_error_feature),
                             st.last_anomaly.temperature_c, st.last_anomaly.vibration_g,
                             st.last_anomaly.voltage_v);
                } else {
                    snprintf(ans, cap, "Monitoring interrupted by %s. No prior anomaly recorded.",
                             blackboxSystemStatusToString(st.operating_status));
                }
            } else if (ai.valid && ai.raw_anomaly) {
                snprintf(ans, cap,
                         "Active %s: MSE=%.6f (%.2fx) grade=%s score=%.1f/10. "
                         "Primary error: %s (%.0f%%), secondary: %s (%.0f%%). "
                         "T=%.1fC Vib=%.3fg Accel=%.3fg V=%.2fV I=%.2fA. %s",
                         (st.operating_status == SYS_STATUS_ANOMALY) ? "ANOMALY" : "PENDING ANOMALY",
                         ai.mse, ai.mse_ratio,
                         aiGradeToString(ai.grade), ai.severity_score,
                         aiFeatureIndexToName(ai.primary_error_feature),
                         ai.feature_contribution_pct[ai.primary_error_feature],
                         aiFeatureIndexToName(ai.secondary_error_feature),
                         ai.feature_contribution_pct[ai.secondary_error_feature],
                         snap.temperature_c, snap.vibration_g, snap.accel_mag_g,
                         snap.voltage_v, snap.current_a,
                         aiGradeToAction(ai.grade));
            } else if (st.has_last_anomaly) {
                char up_str[24];
                blackboxFormatUptime(st.last_anomaly.uptime_ms, up_str, sizeof(up_str));
                snprintf(ans, cap,
                         "Currently NORMAL. Last anomaly at %s: MSE=%.6f (%.2fx) grade=%s — "
                         "primary=%s, secondary=%s. T=%.1fC V=%.2fV.",
                         up_str,
                         st.last_anomaly.mse, st.last_anomaly.mse_ratio,
                         aiGradeToString(st.last_anomaly.grade),
                         aiFeatureIndexToName(st.last_anomaly.primary_error_feature),
                         aiFeatureIndexToName(st.last_anomaly.secondary_error_feature),
                         st.last_anomaly.temperature_c, st.last_anomaly.voltage_v);
            } else {
                snprintf(ans, cap, "No anomaly detected since boot (status: %s).",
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
                         "Last anomaly #%lu at %s: MSE=%.6f (%.2fx) grade=%s score=%.1f. "
                         "T=%.1fC Vib=%.3fg V=%.2fV I=%.2fA primary=%s.",
                         static_cast<unsigned long>(evt.seq_id), up_str,
                         evt.mse, evt.mse_ratio,
                         aiGradeToString(evt.grade), evt.severity_score,
                         evt.temperature_c, evt.vibration_g,
                         evt.voltage_v, evt.current_a,
                         aiFeatureIndexToName(evt.primary_error_feature));
            } else {
                snprintf(ans, cap, "No anomalies in RAM history since boot.");
            }
            break;
        }

        case CMD_GET_ANOMALY_COUNT: {
            snprintf(ans, cap,
                     "Anomalies: %lu confirmed episodes, %lu anomalous frames out of %lu valid inferences. "
                     "Trend alerts: %lu.",
                     static_cast<unsigned long>(st.total_anomaly_count),
                     static_cast<unsigned long>(st.total_anomaly_frames),
                     static_cast<unsigned long>(st.total_inference_count),
                     static_cast<unsigned long>(st.trend_alert_count));
            break;
        }

        case CMD_GET_RECENT_EVENTS: {
            BlackBoxEvent evt;
            if (blackboxGetRecentEvent(0, &evt)) {
                char up_str[24];
                blackboxFormatUptime(evt.uptime_ms, up_str, sizeof(up_str));
                snprintf(ans, cap,
                         "Events: %u/%u in RAM (overwritten=%lu). Latest #%lu: %s (%s) at %s — grade=%s AI=%s.",
                         static_cast<unsigned int>(blackboxGetEventCount()),
                         static_cast<unsigned int>(blackboxGetEventCapacity()),
                         static_cast<unsigned long>(st.overflow_overwrite_count),
                         static_cast<unsigned long>(evt.seq_id),
                         blackboxEventTypeToString(evt.type),
                         blackboxSeverityToString(evt.severity),
                         up_str,
                         aiGradeToString(evt.grade),
                         aiClassificationToString(evt.ai_class));
            } else {
                snprintf(ans, cap, "No events recorded yet.");
            }
            break;
        }

        case CMD_GET_SENSOR_HEALTH: {
            const uint8_t valid_count = countValidFeatures(snap);
            const bool all_ok         = validateSensorData(snap);
            snprintf(ans, cap,
                     "Sensors (%u/5 valid, %s%s): T=%s Vib=%s Accel=%s V=%s I=%s. Faults: %lu.",
                     static_cast<unsigned int>(valid_count),
                     all_ok ? "FULL" : validateSensorDataMinimum(snap) ? "DEGRADED" : "FAULT",
                     mode_tag,
                     sensorErrorToString(snap.temp_err),
                     sensorErrorToString(snap.vib_err),
                     sensorErrorToString(snap.accel_err),
                     sensorErrorToString(snap.volt_err),
                     sensorErrorToString(snap.curr_err),
                     static_cast<unsigned long>(st.total_sensor_fault_count));
            break;
        }

        case CMD_GET_UPTIME: {
            char up_str[24];
            blackboxFormatUptime(blackboxGetUptimeMs(), up_str, sizeof(up_str));
            snprintf(ans, cap, "Uptime: %s. Inferences: %lu. Boot #%lu.",
                     up_str,
                     static_cast<unsigned long>(st.total_inference_count),
                     static_cast<unsigned long>(st.boot_count_nvs));
            break;
        }

        case CMD_GET_BOOT_COUNT: {
            snprintf(ans, cap,
                     "Boot count (NVS): %lu. Inferences this session: %lu. NVS: %s.",
                     static_cast<unsigned long>(st.boot_count_nvs),
                     static_cast<unsigned long>(st.total_inference_count),
                     st.persistent_storage_enabled ? "OK" : "unavailable");
            break;
        }

        case CMD_GET_BLE_STATUS: {
            if (ble_connected) {
                snprintf(ans, cap, "BLE: %s CONNECTED.", BLE_DEVICE_NAME);
            } else if (ble_advertising) {
                snprintf(ans, cap, "BLE: %s DISCONNECTED (advertising).", BLE_DEVICE_NAME);
            } else {
                snprintf(ans, cap, "BLE: %s DISCONNECTED (not advertising).", BLE_DEVICE_NAME);
            }
            break;
        }

        case CMD_GET_MODEL_STATUS: {
            if (model.initialized) {
                snprintf(ans, cap,
                         "Model: %u B, %s→%s, arena %u/%u B, threshold=%.6f (%s), features=%d, inferences=%lu.",
                         static_cast<unsigned int>(model.model_size_bytes),
                         aiTensorTypeToString(model.input_type),
                         aiTensorTypeToString(model.output_type),
                         static_cast<unsigned int>(model.arena_used_bytes),
                         static_cast<unsigned int>(model.arena_total_bytes),
                         model.threshold,
                         model.threshold_from_nvs ? "NVS" : "default",
                         AI_FEATURE_COUNT,
                         static_cast<unsigned long>(model.total_inferences));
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
            const char* ble_tag = ble_connected ? "CONN" : (ble_advertising ? "ADV" : "OFF");
            snprintf(ans, cap,
                     "Diag: %s | Sensors=%u/5 | Model=%s | Arena=%u/%u B | "
                     "MSE=%.6f Grade=%s Score=%.1f | Inf=%lu us | "
                     "Anom=%lu Faults=%lu Boot=%lu BLE=%s Up=%s NVS=%s.",
                     blackboxSystemStatusToString(st.operating_status),
                     static_cast<unsigned int>(countValidFeatures(snap)),
                     model.initialized ? "OK" : aiInitErrorToString(model.init_error),
                     static_cast<unsigned int>(model.arena_used_bytes),
                     static_cast<unsigned int>(model.arena_total_bytes),
                     ai.valid ? ai.mse : NAN,
                     aiGradeToString(ai.grade),
                     ai.severity_score,
                     static_cast<unsigned long>(ai.inference_time_us),
                     static_cast<unsigned long>(st.total_anomaly_count),
                     static_cast<unsigned long>(st.total_sensor_fault_count),
                     static_cast<unsigned long>(st.boot_count_nvs),
                     ble_tag, up_str,
                     st.persistent_storage_enabled ? "OK" : "N/A");
            break;
        }

        case CMD_START_CALIBRATION: {
            if (st.calibration_active) {
                snprintf(ans, cap,
                         "Calibration already in progress (%u/%d samples collected).",
                         static_cast<unsigned int>(st.calibration_sample_count),
                         CALIBRATION_MIN_SAMPLES);
            } else if (!model.initialized) {
                out_response->valid = false;
                snprintf(ans, cap, "Cannot calibrate — AI model not initialized.");
            } else {
                blackboxStartCalibration();
                snprintf(ans, cap,
                         "Calibration started. Collecting %d samples at 2 Hz (~%d seconds). "
                         "Keep system in NORMAL operating condition during calibration.",
                         CALIBRATION_MIN_SAMPLES, CALIBRATION_MIN_SAMPLES / 2);
            }
            break;
        }

        case CMD_ABORT_CALIBRATION: {
            if (!st.calibration_active) {
                snprintf(ans, cap, "No calibration in progress.");
            } else {
                blackboxAbortCalibration();
                snprintf(ans, cap, "Calibration aborted. Threshold unchanged (%.6f).",
                         st.frozen_threshold);
            }
            break;
        }

        case CMD_GET_CALIBRATION_STATUS: {
            if (st.calibration_active) {
                const int pct = static_cast<int>(
                    (static_cast<float>(st.calibration_sample_count) /
                     static_cast<float>(CALIBRATION_MIN_SAMPLES)) * 100.0f
                );
                snprintf(ans, cap,
                         "Calibration ACTIVE: %u/%d samples (%d%%). "
                         "Max MSE seen so far: %.6f.",
                         static_cast<unsigned int>(st.calibration_sample_count),
                         CALIBRATION_MIN_SAMPLES, pct,
                         st.calibration_mse_max);
            } else if (st.threshold_from_nvs) {
                snprintf(ans, cap,
                         "Calibration complete. Threshold %.6f loaded from NVS (boot #%lu).",
                         st.frozen_threshold,
                         static_cast<unsigned long>(st.boot_count_nvs));
            } else {
                snprintf(ans, cap,
                         "No calibration done yet. Using default threshold %.6f. "
                         "Say 'start calibration' to calibrate on real hardware.",
                         st.frozen_threshold);
            }
            break;
        }

        // ================================================================
        // CAR DOMAIN COMMANDS
        // ================================================================

        case CMD_CAR_IS_IT_SAFE_TO_DRIVE: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap,
                         "SAFETY UNKNOWN — AI monitoring is offline (sensors: %u/5 valid). "
                         "Do NOT drive until all sensors are confirmed operational.",
                         static_cast<unsigned int>(countValidFeatures(snap)));
                break;
            }
            switch (ai.grade) {
                case GRADE_NORMAL:
                    snprintf(ans, cap,
                             "YES — safe to drive. All car systems read normal: "
                             "engine %.1fC, vibration %.3fg, battery %.2fV, current %.2fA. "
                             "AI grade: NORMAL (confidence %.0f%%). Continue driving normally.",
                             snap.temperature_c, snap.vibration_g,
                             snap.voltage_v, snap.current_a,
                             ai.confidence * 100.0f);
                    break;
                case GRADE_LOW:
                    snprintf(ans, cap,
                             "CAUTION — drive with care. A minor anomaly is detected (grade LOW, score %.1f/10). "
                             "Engine %.1fC, battery %.2fV, vibration %.3fg. "
                             "Primary concern: %s. Monitor closely; plan a workshop visit soon.",
                             ai.severity_score, snap.temperature_c,
                             snap.voltage_v, snap.vibration_g,
                             aiFeatureIndexToName(ai.primary_error_feature));
                    break;
                case GRADE_MEDIUM:
                    snprintf(ans, cap,
                             "DRIVE TO WORKSHOP — do not ignore. Grade MEDIUM (score %.1f/10). "
                             "Engine %.1fC, battery %.2fV, primary fault: %s. "
                             "Avoid high speeds or long trips until repaired.",
                             ai.severity_score, snap.temperature_c,
                             snap.voltage_v,
                             aiFeatureIndexToName(ai.primary_error_feature));
                    break;
                case GRADE_HIGH:
                    snprintf(ans, cap,
                             "DO NOT DRIVE FAR — grade HIGH (score %.1f/10). "
                             "Engine %.1fC, vibration %.3fg, battery %.2fV. "
                             "Primary fault: %s (%.0f%% of error). Pull over when safe and inspect immediately.",
                             ai.severity_score, snap.temperature_c,
                             snap.vibration_g, snap.voltage_v,
                             aiFeatureIndexToName(ai.primary_error_feature),
                             ai.feature_contribution_pct[ai.primary_error_feature]);
                    break;
                case GRADE_CRITICAL:
                default:
                    snprintf(ans, cap,
                             "STOP IMMEDIATELY — grade CRITICAL (score %.1f/10). "
                             "Engine %.1fC, battery %.2fV, vibration %.3fg. "
                             "Primary: %s, secondary: %s. Risk of serious damage or accident. "
                             "Pull over safely and call for assistance.",
                             ai.severity_score, snap.temperature_c,
                             snap.voltage_v, snap.vibration_g,
                             aiFeatureIndexToName(ai.primary_error_feature),
                             aiFeatureIndexToName(ai.secondary_error_feature));
                    break;
            }
            break;
        }

        case CMD_CAR_WHAT_IS_WRONG: {
            if (!ai.valid || !ai.raw_anomaly) {
                if (st.has_last_anomaly) {
                    char up_str[24];
                    blackboxFormatUptime(st.last_anomaly.uptime_ms, up_str, sizeof(up_str));
                    snprintf(ans, cap,
                             "Currently no active fault. Last recorded fault at %s: "
                             "primary fault was %s (secondary: %s). "
                             "Engine was %.1fC, battery %.2fV.",
                             up_str,
                             aiFeatureIndexToName(st.last_anomaly.primary_error_feature),
                             aiFeatureIndexToName(st.last_anomaly.secondary_error_feature),
                             st.last_anomaly.temperature_c, st.last_anomaly.voltage_v);
                } else {
                    snprintf(ans, cap,
                             "No fault detected. All car systems normal. "
                             "Engine %.1fC, battery %.2fV, vibration %.3fg, current %.2fA.",
                             snap.temperature_c, snap.voltage_v,
                             snap.vibration_g, snap.current_a);
                }
            } else {
                // Active anomaly — translate sensor errors into car-language
                const uint8_t pf  = ai.primary_error_feature;
                const uint8_t sf  = ai.secondary_error_feature;
                const float   pct = ai.feature_contribution_pct[pf];

                // Build car-domain fault description from primary feature
                const char* fault_desc = "";
                const char* car_part   = "";
                if (pf == 0) {
                    fault_desc = snap.temperature_c > 100.0f
                        ? "ENGINE OVERHEATING — coolant/engine temperature too high"
                        : "Abnormal engine temperature";
                    car_part = "Check coolant level, radiator, thermostat, water pump.";
                } else if (pf == 1) {
                    fault_desc = snap.vibration_g > 0.6f
                        ? "SEVERE ENGINE OR WHEEL VIBRATION"
                        : "Abnormal vibration detected";
                    car_part = "Check wheel balance, tyre pressure, engine mounts, driveshaft.";
                } else if (pf == 2) {
                    fault_desc = "Abnormal shock/suspension response";
                    car_part = "Check shock absorbers, suspension, tyre pressure.";
                } else if (pf == 3) {
                    fault_desc = snap.voltage_v < 12.0f
                        ? "LOW BATTERY VOLTAGE — battery may be dying or alternator failing"
                        : snap.voltage_v > 15.0f
                        ? "OVERVOLTAGE — alternator may be overcharging"
                        : "Abnormal battery/charging voltage";
                    car_part = "Check car battery, alternator, charging circuit.";
                } else if (pf == 4) {
                    fault_desc = snap.current_a > 20.0f
                        ? "HIGH ELECTRICAL LOAD — possible short circuit or relay fault"
                        : "Abnormal electrical current draw";
                    car_part = "Check fuses, relays, alternator output, electrical accessories.";
                }

                snprintf(ans, cap,
                         "FAULT DETECTED — Grade %s (%.1f/10). "
                         "Primary: %s (%.0f%% of error). %s "
                         "Secondary: %s. "
                         "Engine=%.1fC Vib=%.3fg Batt=%.2fV Curr=%.2fA. %s",
                         aiGradeToString(ai.grade), ai.severity_score,
                         fault_desc, pct, car_part,
                         aiFeatureIndexToName(sf),
                         snap.temperature_c, snap.vibration_g,
                         snap.voltage_v, snap.current_a,
                         aiGradeToAction(ai.grade));
            }
            break;
        }

        case CMD_CAR_HOW_TO_FIX: {
            if (!ai.valid || !ai.raw_anomaly) {
                snprintf(ans, cap,
                         "No active fault detected — nothing to fix right now. "
                         "Car is reading normal (engine %.1fC, batt %.2fV, vib %.3fg). "
                         "Perform routine maintenance: check oil, coolant, tyre pressure, and battery terminals regularly.",
                         snap.temperature_c, snap.voltage_v, snap.vibration_g);
                break;
            }
            const uint8_t pf = ai.primary_error_feature;
            // Per-feature repair guidance
            const char* steps = "";
            if (pf == 0) {
                if (snap.temperature_c > 110.0f) {
                    steps = "1) STOP ENGINE immediately — risk of head gasket failure. "
                            "2) Let engine cool for 30 min before opening bonnet. "
                            "3) Check coolant level in expansion tank (cold engine only). "
                            "4) Check for coolant leaks under the car. "
                            "5) Check radiator fan operation. "
                            "6) If coolant OK, suspect thermostat or water pump — take to mechanic.";
                } else if (snap.temperature_c > 95.0f) {
                    steps = "1) Reduce engine load (turn off A/C, slow down). "
                            "2) Check coolant level when engine is COLD. "
                            "3) Inspect radiator for blockages or leaks. "
                            "4) Check coolant fan fuse and relay. "
                            "5) Schedule workshop visit — possible thermostat fault.";
                } else {
                    steps = "1) Monitor engine temperature gauge on dashboard. "
                            "2) Check coolant level and top up if low. "
                            "3) Ensure no leaks visible under the car. "
                            "4) Replace coolant if older than 2 years.";
                }
            } else if (pf == 1) {
                if (snap.vibration_g > 0.6f) {
                    steps = "1) Pull over safely and check all 4 tyres for damage or pressure loss. "
                            "2) Inspect for loose wheel nuts. "
                            "3) Check for bent rim or unbalanced wheel. "
                            "4) At workshop: balance wheels and check driveshaft for damage. "
                            "5) Check engine mounts if vibration felt through steering.";
                } else {
                    steps = "1) Check tyre pressures (inflate to manufacturer spec). "
                            "2) Schedule wheel alignment and balance check. "
                            "3) Inspect engine mounts for wear. "
                            "4) Check exhaust system for loose brackets.";
                }
            } else if (pf == 2) {
                steps = "1) Check tyre pressures on all 4 wheels. "
                        "2) Inspect shock absorbers for oil leaks. "
                        "3) Drive slowly over bumps — listen for knocking sounds. "
                        "4) At workshop: inspect suspension bushings, ball joints, and shock absorbers. "
                        "5) Consider replacing worn suspension components.";
            } else if (pf == 3) {
                if (snap.voltage_v < 11.5f) {
                    steps = "1) URGENT — do not turn engine off, you may not restart. "
                            "2) Drive directly to nearest garage or auto parts store. "
                            "3) Have battery load-tested (battery may need replacement). "
                            "4) Have alternator output checked (should be 13.8–14.4V when running). "
                            "5) Check battery terminals for corrosion — clean with baking soda solution.";
                } else if (snap.voltage_v > 15.0f) {
                    steps = "1) Possible alternator overcharging — can damage battery. "
                            "2) Take to electrician immediately. "
                            "3) Have voltage regulator inside alternator tested. "
                            "4) Do not leave vehicle on charge overnight.";
                } else {
                    steps = "1) Check battery terminal tightness and corrosion. "
                            "2) Have battery tested (should hold 12.6V fully charged). "
                            "3) Have alternator tested at idle and rev (should read 13.8–14.4V). "
                            "4) Check for parasitic drain if battery goes flat overnight.";
                }
            } else if (pf == 4) {
                if (snap.current_a > 20.0f) {
                    steps = "1) POSSIBLE SHORT CIRCUIT — switch off non-essential electrical loads. "
                            "2) Check all fuses in fuse box (under bonnet and dashboard). "
                            "3) Do NOT ignore — high current can cause fire. "
                            "4) Take to auto electrician for circuit diagnosis.";
                } else {
                    steps = "1) Check if any electrical accessories were left on. "
                            "2) Inspect alternator belt for wear or slipping. "
                            "3) Have alternator output tested. "
                            "4) Check fuse box for blown or discoloured fuses.";
                }
            } else {
                steps = "1) Run full diagnostics (say 'run diagnostics'). "
                        "2) Review the fault history (say 'show fault history'). "
                        "3) Check all fluid levels: oil, coolant, brake fluid. "
                        "4) Take to a qualified mechanic for a code scan.";
            }

            snprintf(ans, cap,
                     "HOW TO FIX — Primary fault: %s (grade %s, score %.1f/10). "
                     "%s",
                     aiFeatureIndexToName(pf),
                     aiGradeToString(ai.grade), ai.severity_score,
                     steps);
            break;
        }

        case CMD_CAR_ENGINE_TEMP: {
            const bool t_ok = (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) != 0;
            if (!t_ok) {
                out_response->valid = false;
                snprintf(ans, cap,
                         "Engine temperature sensor unavailable (%s). "
                         "If dashboard temp gauge is rising, pull over immediately.",
                         sensorErrorToString(snap.temp_err));
                break;
            }
            const float t = snap.temperature_c;
            if (t > 110.0f) {
                snprintf(ans, cap,
                         "CRITICAL OVERHEAT — %.1fC. Stop engine NOW. "
                         "Risk of head gasket failure, engine seizure. "
                         "Do NOT open coolant cap until cold (burns risk). Call for tow.",
                         t);
            } else if (t > 100.0f) {
                snprintf(ans, cap,
                         "HIGH ENGINE TEMP — %.1fC (normal 80-95C). "
                         "Reduce load, turn off A/C, monitor closely. "
                         "Check coolant level when cold. Drive to workshop today. "
                         "Rate of change: %+.2fC/s.",
                         t, snap.temp_rate_c_s);
            } else if (t > 95.0f) {
                snprintf(ans, cap,
                         "Elevated engine temp — %.1fC (normal 80-95C). "
                         "Could be heavy traffic, hot day, or early cooling issue. "
                         "Monitor. Rate: %+.2fC/s.",
                         t, snap.temp_rate_c_s);
            } else if (t < 40.0f) {
                snprintf(ans, cap,
                         "Cold engine — %.1fC. Normal at startup. "
                         "Avoid high revs until needle reaches normal (80-95C). "
                         "Rate: %+.2fC/s.",
                         t, snap.temp_rate_c_s);
            } else {
                snprintf(ans, cap,
                         "Engine temp NORMAL — %.1fC (expected 80-95C when warm). "
                         "No thermal fault detected. Rate: %+.2fC/s.",
                         t, snap.temp_rate_c_s);
            }
            break;
        }

        case CMD_CAR_BATTERY: {
            const bool v_ok = (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) != 0;
            const bool i_ok = (snap.valid_flags & SENSOR_FLAG_CURR_VALID) != 0;
            if (!v_ok) {
                out_response->valid = false;
                snprintf(ans, cap,
                         "Battery sensor unavailable (%s). "
                         "If dashboard battery light is on, do not turn engine off.",
                         sensorErrorToString(snap.volt_err));
                break;
            }
            const float v = snap.voltage_v;
            const float i = i_ok ? snap.current_a : NAN;

            if (v < 11.0f) {
                snprintf(ans, cap,
                         "CRITICAL — Battery voltage %.2fV (critical low, normal 12.6V static / 13.8-14.4V running). "
                         "Current draw: %s. "
                         "Battery nearly dead. Do not switch off. Drive to garage immediately. "
                         "May not restart if engine stopped.",
                         v, i_ok ? (char[12]){0} : "N/A");
                // simpler: just format inline
                snprintf(ans, cap,
                         "CRITICAL — Battery voltage %.2fV (normal: 12.6V static, 13.8-14.4V running). "
                         "Battery near dead. Do NOT switch off engine — may not restart. "
                         "Drive to garage immediately. Have battery and alternator tested.",
                         v);
            } else if (v < 12.0f) {
                snprintf(ans, cap,
                         "LOW battery — %.2fV (normal 12.6V). "
                         "%s"
                         "Battery may be failing or alternator undercharging. "
                         "Have load test done. Check alternator belt.",
                         v,
                         i_ok ? "" : "");
            } else if (v > 15.0f) {
                snprintf(ans, cap,
                         "OVERVOLTAGE — %.2fV (max safe 14.4V when running). "
                         "Alternator may be overcharging — can damage battery. "
                         "Take to auto electrician. Check voltage regulator.",
                         v);
            } else if (v >= 13.8f && v <= 14.4f) {
                snprintf(ans, cap,
                         "Battery GOOD — %.2fV (alternator charging correctly, 13.8-14.4V). "
                         "%s"
                         "No charging fault detected.",
                         v,
                         i_ok ? "" : "");
            } else {
                snprintf(ans, cap,
                         "Battery voltage %.2fV — normal range. "
                         "%sRate: %+.3fV/s.",
                         v,
                         i_ok ? "" : "",
                         snap.volt_rate_v_s);
            }
            break;
        }

        case CMD_CAR_VIBRATION: {
            const bool vib_ok = (snap.valid_flags & SENSOR_FLAG_VIB_VALID) != 0;
            if (!vib_ok) {
                out_response->valid = false;
                snprintf(ans, cap,
                         "Vibration sensor unavailable (%s). "
                         "If car is physically shaking, reduce speed and inspect tyres.",
                         sensorErrorToString(snap.vib_err));
                break;
            }
            const float vib = snap.vibration_g;
            const float acc = (snap.valid_flags & SENSOR_FLAG_ACCEL_VALID) ? snap.accel_mag_g : NAN;
            if (vib > 0.6f) {
                snprintf(ans, cap,
                         "SEVERE VIBRATION — %.3fg RMS (normal < 0.1g). "
                         "Accel mag: %s. "
                         "Possible causes: tyre blowout, broken wheel, engine misfire, failed driveshaft. "
                         "Reduce speed gradually — do NOT brake hard. Pull over and inspect wheels and tyres immediately.",
                         vib,
                         !isnan(acc) ? "see accel" : "N/A");
                // cleaner:
                snprintf(ans, cap,
                         "SEVERE VIBRATION — %.3fg RMS. Possible: tyre blowout, wheel damage, engine misfire, driveshaft. "
                         "Reduce speed carefully. Pull over. Inspect tyres and wheels. Do NOT drive at speed.",
                         vib);
            } else if (vib > 0.3f) {
                snprintf(ans, cap,
                         "HIGH VIBRATION — %.3fg RMS. Causes: unbalanced wheels, worn tyres, engine mounts, brake disc warp. "
                         "Check tyre pressures now. Book wheel balance and alignment. "
                         "Inspect brake discs if vibration worsens under braking.",
                         vib);
            } else if (vib > 0.15f) {
                snprintf(ans, cap,
                         "MODERATE VIBRATION — %.3fg RMS. "
                         "Possible: slight wheel imbalance, minor tyre wear, minor engine roughness. "
                         "Monitor. Book tyre balance and rotation at next service.",
                         vib);
            } else {
                snprintf(ans, cap,
                         "Vibration NORMAL — %.3fg RMS. No significant engine or wheel vibration detected.",
                         vib);
            }
            break;
        }

        case CMD_CAR_ELECTRICAL: {
            const bool v_ok = (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) != 0;
            const bool i_ok = (snap.valid_flags & SENSOR_FLAG_CURR_VALID) != 0;
            if (!v_ok && !i_ok) {
                out_response->valid = false;
                snprintf(ans, cap,
                         "Electrical sensors unavailable. Cannot assess charging system.");
                break;
            }
            const float v = v_ok ? snap.voltage_v : NAN;
            const float i = i_ok ? snap.current_a  : NAN;
            const float p = (v_ok && i_ok) ? snap.power_w : NAN;

            const bool low_volt     = v_ok && v < 12.0f;
            const bool over_volt    = v_ok && v > 15.0f;
            const bool high_current = i_ok && i > 20.0f;
            const bool is_anomaly   = ai.valid && ai.raw_anomaly &&
                                      (ai.primary_error_feature == 3 ||
                                       ai.primary_error_feature == 4);

            if (high_current) {
                snprintf(ans, cap,
                         "HIGH CURRENT DRAW — %.2fA (normal < 10A at idle). "
                         "Battery %.2fV. Possible short circuit or relay stuck on. "
                         "Check fuse box immediately. Do not leave unattended. "
                         "Take to auto electrician for circuit tracing.",
                         i, v_ok ? v : NAN);
            } else if (over_volt) {
                snprintf(ans, cap,
                         "OVERVOLTAGE — %.2fV (normal 13.8-14.4V). Current: %.2fA. "
                         "Alternator voltage regulator may have failed. "
                         "Overcharging damages battery rapidly. See auto electrician today.",
                         v, i_ok ? i : NAN);
            } else if (low_volt) {
                snprintf(ans, cap,
                         "CHARGING FAULT — Battery %.2fV (should be 13.8-14.4V when running). "
                         "Current: %s. "
                         "Alternator may not be charging. Check alternator belt, fuse, and connections. "
                         "Have alternator output tested. Battery may drain to zero.",
                         v,
                         i_ok ? "see reading" : "N/A");
                snprintf(ans, cap,
                         "CHARGING FAULT — Battery %.2fV when running (normal 13.8-14.4V). "
                         "Current: %.2f A. Alternator may not be charging. "
                         "Check alternator belt, fuse, and wiring. Have alternator tested urgently.",
                         v, i_ok ? i : 0.0f);
            } else if (is_anomaly) {
                snprintf(ans, cap,
                         "ELECTRICAL ANOMALY — Grade %s. Batt %.2fV, Current %.2fA, Power %.1fW. "
                         "Primary: %s. %s",
                         aiGradeToString(ai.grade),
                         v_ok ? v : NAN, i_ok ? i : NAN, !isnan(p) ? p : NAN,
                         aiFeatureIndexToName(ai.primary_error_feature),
                         aiGradeToAction(ai.grade));
            } else {
                snprintf(ans, cap,
                         "Electrical system NORMAL — Batt %.2fV, Current %.2fA, Power %.1fW. "
                         "Charging voltage in range (13.8-14.4V = healthy alternator).",
                         v_ok ? v : NAN, i_ok ? i : NAN, !isnan(p) ? p : NAN);
            }
            break;
        }

        case CMD_CAR_FAULT_HISTORY: {
            const uint8_t count = blackboxGetEventCount();
            if (count == 0) {
                snprintf(ans, cap,
                         "No fault history recorded this session (boot #%lu). "
                         "Car has been running normally since last power-on.",
                         static_cast<unsigned long>(st.boot_count_nvs));
                break;
            }
            // Show last 3 fault events
            char history[380] = "";
            uint8_t shown = 0;
            for (uint8_t i = 0; i < count && shown < 3; ++i) {
                BlackBoxEvent evt;
                if (!blackboxGetRecentEvent(i, &evt)) continue;
                if (evt.type != EVENT_AI_ANOMALY  &&
                    evt.type != EVENT_SENSOR_FAULT &&
                    evt.type != EVENT_AI_FAULT     &&
                    evt.type != EVENT_TREND_RISING) continue;
                char up_str[24];
                blackboxFormatUptime(evt.uptime_ms, up_str, sizeof(up_str));

                // Translate to car terms
                const char* car_fault = "";
                if (evt.type == EVENT_AI_ANOMALY) {
                    if      (evt.primary_error_feature == 0) car_fault = "Engine temp fault";
                    else if (evt.primary_error_feature == 1) car_fault = "Engine/wheel vibration";
                    else if (evt.primary_error_feature == 2) car_fault = "Suspension/shock fault";
                    else if (evt.primary_error_feature == 3) car_fault = "Battery/charging fault";
                    else if (evt.primary_error_feature == 4) car_fault = "Electrical current fault";
                    else                                     car_fault = "AI anomaly";
                } else if (evt.type == EVENT_SENSOR_FAULT) {
                    car_fault = "Sensor disconnected";
                } else if (evt.type == EVENT_AI_FAULT) {
                    car_fault = "AI monitor offline";
                } else if (evt.type == EVENT_TREND_RISING) {
                    car_fault = "Worsening fault trend";
                }

                char entry[120];
                snprintf(entry, sizeof(entry),
                         "[%s] %s grade=%s score=%.1f; ",
                         up_str, car_fault,
                         aiGradeToString(evt.grade), evt.severity_score);
                strncat(history, entry, sizeof(history) - strlen(history) - 1);
                shown++;
            }

            if (shown == 0) {
                snprintf(ans, cap,
                         "No fault events in history (boot #%lu). Car running normally.",
                         static_cast<unsigned long>(st.boot_count_nvs));
            } else {
                snprintf(ans, cap,
                         "Fault history (last %u, boot #%lu, total anomalies=%lu): %s",
                         shown,
                         static_cast<unsigned long>(st.boot_count_nvs),
                         static_cast<unsigned long>(st.total_anomaly_count),
                         history);
            }
            break;
        }

        case CMD_CAR_URGENCY: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap,
                         "Urgency UNKNOWN — AI offline (sensors: %u/5). "
                         "If car feels wrong, stop driving and call for help.",
                         static_cast<unsigned int>(countValidFeatures(snap)));
                break;
            }
            switch (ai.grade) {
                case GRADE_NORMAL:
                    snprintf(ans, cap,
                             "URGENCY: LOW — no fault detected. Continue driving normally. "
                             "Engine %.1fC, battery %.2fV, vibration %.3fg all normal.",
                             snap.temperature_c, snap.voltage_v, snap.vibration_g);
                    break;
                case GRADE_LOW:
                    snprintf(ans, cap,
                             "URGENCY: LOW-MEDIUM — minor anomaly (score %.1f/10). "
                             "You can keep driving today but book a garage appointment within 1-2 days. "
                             "Primary concern: %s. Watch for worsening.",
                             ai.severity_score,
                             aiFeatureIndexToName(ai.primary_error_feature));
                    break;
                case GRADE_MEDIUM:
                    snprintf(ans, cap,
                             "URGENCY: MEDIUM — fault confirmed (score %.1f/10). "
                             "Drive to nearest garage today. Avoid motorway driving. "
                             "Primary: %s. Do not delay — could worsen quickly.",
                             ai.severity_score,
                             aiFeatureIndexToName(ai.primary_error_feature));
                    break;
                case GRADE_HIGH:
                    snprintf(ans, cap,
                             "URGENCY: HIGH — significant fault (score %.1f/10). "
                             "STOP at next safe place. Do NOT continue a long journey. "
                             "Call breakdown service or drive very slowly to nearest garage. "
                             "Primary fault: %s. Secondary: %s.",
                             ai.severity_score,
                             aiFeatureIndexToName(ai.primary_error_feature),
                             aiFeatureIndexToName(ai.secondary_error_feature));
                    break;
                case GRADE_CRITICAL:
                default:
                    snprintf(ans, cap,
                             "URGENCY: CRITICAL — PULL OVER NOW (score %.1f/10). "
                             "Engine %.1fC, battery %.2fV, vibration %.3fg. "
                             "Continuing to drive risks accident or severe mechanical damage. "
                             "Switch on hazard lights, coast to a safe stop, call for roadside assistance.",
                             ai.severity_score,
                             snap.temperature_c, snap.voltage_v, snap.vibration_g);
                    break;
            }
            break;
        }

        case CMD_CAR_FULL_REPORT: {
            const bool t_ok   = (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) != 0;
            const bool vib_ok = (snap.valid_flags & SENSOR_FLAG_VIB_VALID)  != 0;
            const bool v_ok   = (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) != 0;
            const bool i_ok   = (snap.valid_flags & SENSOR_FLAG_CURR_VALID) != 0;
            char up_str[24];
            blackboxFormatUptime(blackboxGetUptimeMs(), up_str, sizeof(up_str));

            snprintf(ans, cap,
                     "CAR REPORT [%s, boot #%lu]: "
                     "STATUS=%s | Grade=%s | Score=%.1f/10 | "
                     "Engine=%s | "
                     "Battery=%s | "
                     "Vibration=%s | "
                     "Current=%s | "
                     "Faults=%lu | Trend=%s. %s",
                     up_str,
                     static_cast<unsigned long>(st.boot_count_nvs),
                     blackboxSystemStatusToString(st.operating_status),
                     aiGradeToString(ai.grade), ai.valid ? ai.severity_score : 0.0f,
                     t_ok   ? (snap.temperature_c > 100.0f ? "OVERHEAT"
                                : snap.temperature_c > 95.0f ? "HIGH"
                                : "OK") : "SENSOR_ERR",
                     v_ok   ? (snap.voltage_v < 12.0f ? "LOW"
                                : snap.voltage_v > 15.0f ? "OVER"
                                : "OK") : "SENSOR_ERR",
                     vib_ok ? (snap.vibration_g > 0.4f ? "HIGH"
                                : snap.vibration_g > 0.15f ? "MODERATE"
                                : "OK") : "SENSOR_ERR",
                     i_ok   ? (snap.current_a > 20.0f ? "HIGH"
                                : "OK") : "SENSOR_ERR",
                     static_cast<unsigned long>(st.total_anomaly_count),
                     aiTrendToString(trend.direction),
                     ai.valid && ai.raw_anomaly
                         ? aiGradeToAction(ai.grade)
                         : "All car systems reading within normal parameters.");
            break;
        }

        case CMD_GET_WATCHDOG_STATUS: {
            const AiWatchdogStatus& wdg = aiWatchdogGetStatus();
            snprintf(ans, cap,
                     "AI Watchdog: %s | Healthy=%s | Fault=%s | "
                     "LastValidMs=%lu | ConsecErrors=%u | FrozenCount=%u | "
                     "TotalFaults=%lu | ReInitCount=%lu | LastMSE=%.6f.",
                     wdg.healthy ? "HEALTHY" : "FAULT",
                     wdg.healthy ? "YES" : "NO",
                     aiWatchdogFaultToString(wdg.fault),
                     static_cast<unsigned long>(wdg.last_valid_ms),
                     static_cast<unsigned int>(wdg.consecutive_errors),
                     static_cast<unsigned int>(wdg.frozen_mse_count),
                     static_cast<unsigned long>(wdg.total_fault_count),
                     static_cast<unsigned long>(wdg.total_reinit_count),
                     wdg.last_mse);
            break;
        }

        case CMD_GET_FUSION_STATE: {
            // Build fusion from latest snapshot
            const bool t_ok   = (snap.valid_flags & SENSOR_FLAG_TEMP_VALID)  != 0;
            const bool vib_ok = (snap.valid_flags & SENSOR_FLAG_VIB_VALID)   != 0;
            const bool acc_ok = (snap.valid_flags & SENSOR_FLAG_ACCEL_VALID) != 0;
            const bool v_ok   = (snap.valid_flags & SENSOR_FLAG_VOLT_VALID)  != 0;
            const bool i_ok   = (snap.valid_flags & SENSOR_FLAG_CURR_VALID)  != 0;

            // Inline fusion computation (avoid including ai_fusion.h in .cpp — use raw logic)
            bool thermal_vib  = t_ok && vib_ok && snap.temperature_c > 95.0f && snap.vibration_g > 0.35f;
            bool batt_load    = v_ok && i_ok   && snap.voltage_v < 12.0f && snap.current_a > 18.0f;
            bool thermal_elec = t_ok && i_ok   && snap.temperature_c > 95.0f && snap.current_a > 18.0f;
            bool susp_shock   = acc_ok && vib_ok && snap.accel_mag_g > 1.25f && snap.vibration_g > 0.35f;
            bool pwr_anom     = v_ok && i_ok   && (snap.voltage_v * snap.current_a) > 280.0f;
            bool any_fusion   = thermal_vib || batt_load || thermal_elec || susp_shock || pwr_anom;

            if (!any_fusion) {
                snprintf(ans, cap,
                         "Sensor Fusion: NO compound faults detected. "
                         "Engine %.1fC, batt %.2fV, vib %.3fg, current %.2fA — "
                         "all operating independently and within normal coupling patterns.",
                         snap.temperature_c, snap.voltage_v, snap.vibration_g, snap.current_a);
            } else {
                char flags[200] = "";
                if (thermal_vib)  strncat(flags, "THERMAL+VIBRATION | ",  sizeof(flags)-strlen(flags)-1);
                if (batt_load)    strncat(flags, "BATTERY+HIGH_LOAD | ",  sizeof(flags)-strlen(flags)-1);
                if (thermal_elec) strncat(flags, "THERMAL+ELECTRICAL | ", sizeof(flags)-strlen(flags)-1);
                if (susp_shock)   strncat(flags, "SUSPENSION_SHOCK | ",   sizeof(flags)-strlen(flags)-1);
                if (pwr_anom)     strncat(flags, "POWER_ANOMALY | ",      sizeof(flags)-strlen(flags)-1);
                snprintf(ans, cap,
                         "FUSION ALERT: %s"
                         "Engine=%.1fC Vib=%.3fg Batt=%.2fV Curr=%.2fA. "
                         "Compound faults are more serious than single-sensor anomalies — inspect immediately.",
                         flags, snap.temperature_c, snap.vibration_g,
                         snap.voltage_v, snap.current_a);
            }
            break;
        }

        case CMD_HELP: {
            snprintf(ans, cap,
                     "CAR QUESTIONS: 'is it safe to drive', 'what is wrong', "
                     "'how to fix this', 'engine temperature', 'battery', "
                     "'why is car vibrating', 'electrical problem', "
                     "'show fault history', 'how urgent is this', 'full car report'. "
                     "AI HEALTH: 'watchdog status', 'sensor fusion', 'compound fault'. "
                     "TECH: status, AI status, confidence, severity, grade, trend, "
                     "feature errors, sensor health, diagnostics, calibration.");
            break;
        }

        case CMD_UNKNOWN:
        default: {
            out_response->valid = false;
            snprintf(ans, cap,
                     "Unrecognized question. Car questions: 'what is wrong?', "
                     "'is it safe to drive?', 'how to fix this?', 'full car report'. "
                     "Or say 'help' for all commands.");
            break;
        }
    }
}

// ============================================================================
// STRING HELPERS
// ============================================================================

const char* assistantCommandToString(AssistantCommand cmd) {
    switch (cmd) {
        case CMD_GET_TEMPERATURE:      return "GET_TEMPERATURE";
        case CMD_GET_VIBRATION:        return "GET_VIBRATION";
        case CMD_GET_VOLTAGE:          return "GET_VOLTAGE";
        case CMD_GET_CURRENT:          return "GET_CURRENT";
        case CMD_GET_POWER:            return "GET_POWER";
        case CMD_GET_ACCEL_MAG:        return "GET_ACCEL_MAG";
        case CMD_GET_STATUS:           return "GET_STATUS";
        case CMD_GET_AI_STATUS:        return "GET_AI_STATUS";
        case CMD_GET_THRESHOLD:        return "GET_THRESHOLD";
        case CMD_GET_CONFIDENCE:       return "GET_CONFIDENCE";
        case CMD_GET_SEVERITY:         return "GET_SEVERITY";
        case CMD_GET_GRADE:            return "GET_GRADE";
        case CMD_GET_TREND:            return "GET_TREND";
        case CMD_GET_FEATURE_ERRORS:   return "GET_FEATURE_ERRORS";
        case CMD_GET_OUT_OF_RANGE:     return "GET_OUT_OF_RANGE";
        case CMD_EXPLAIN_LAST_ANOMALY: return "EXPLAIN_LAST_ANOMALY";
        case CMD_GET_LAST_ANOMALY:     return "GET_LAST_ANOMALY";
        case CMD_GET_ANOMALY_COUNT:    return "GET_ANOMALY_COUNT";
        case CMD_GET_RECENT_EVENTS:    return "GET_RECENT_EVENTS";
        case CMD_GET_SENSOR_HEALTH:    return "GET_SENSOR_HEALTH";
        case CMD_GET_UPTIME:           return "GET_UPTIME";
        case CMD_GET_BOOT_COUNT:       return "GET_BOOT_COUNT";
        case CMD_GET_BLE_STATUS:       return "GET_BLE_STATUS";
        case CMD_GET_MODEL_STATUS:     return "GET_MODEL_STATUS";
        case CMD_RUN_DIAGNOSTICS:      return "RUN_DIAGNOSTICS";
        case CMD_START_CALIBRATION:      return "START_CALIBRATION";
        case CMD_ABORT_CALIBRATION:      return "ABORT_CALIBRATION";
        case CMD_GET_CALIBRATION_STATUS: return "GET_CALIBRATION_STATUS";
        case CMD_CAR_IS_IT_SAFE_TO_DRIVE:  return "CAR_IS_IT_SAFE_TO_DRIVE";
        case CMD_CAR_WHAT_IS_WRONG:        return "CAR_WHAT_IS_WRONG";
        case CMD_CAR_HOW_TO_FIX:           return "CAR_HOW_TO_FIX";
        case CMD_CAR_ENGINE_TEMP:          return "CAR_ENGINE_TEMP";
        case CMD_CAR_BATTERY:              return "CAR_BATTERY";
        case CMD_CAR_VIBRATION:            return "CAR_VIBRATION";
        case CMD_CAR_ELECTRICAL:           return "CAR_ELECTRICAL";
        case CMD_CAR_FAULT_HISTORY:        return "CAR_FAULT_HISTORY";
        case CMD_CAR_URGENCY:              return "CAR_URGENCY";
        case CMD_CAR_FULL_REPORT:          return "CAR_FULL_REPORT";
        case CMD_GET_WATCHDOG_STATUS:      return "GET_WATCHDOG_STATUS";
        case CMD_GET_FUSION_STATE:         return "GET_FUSION_STATE";
        case CMD_HELP:                     return "HELP";
        default:                           return "UNKNOWN";
    }
}

uint32_t assistantGetLastParseTimeUs() {
    return g_last_parse_time_us;
}
