#include "blackbox_manager.h"

#include <Arduino.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static_assert(BLACKBOX_EVENT_CAPACITY >= 1 && BLACKBOX_EVENT_CAPACITY <= 255,
              "BLACKBOX_EVENT_CAPACITY must be between 1 and 255");

namespace {

// Fixed-size circular buffer in static SRAM (volatile; lost on power-off)
BlackBoxEvent g_event_ring[BLACKBOX_EVENT_CAPACITY];
uint8_t       g_ring_head  = 0;   // Next write slot [0 .. BLACKBOX_EVENT_CAPACITY-1]
uint8_t       g_ring_count = 0;   // Stored entries  [0 .. BLACKBOX_EVENT_CAPACITY]
uint32_t      g_next_seq   = 1;

BlackBoxState g_state = {};

// Edge-detection state for fault/anomaly episodes
bool g_prev_sensor_fault = false;

void pushEventToRing(const BlackBoxEvent& evt) {
    g_event_ring[g_ring_head] = evt;
    g_ring_head = static_cast<uint8_t>((g_ring_head + 1U) % BLACKBOX_EVENT_CAPACITY);
    if (g_ring_count < BLACKBOX_EVENT_CAPACITY) {
        g_ring_count++;
    }
    g_state.last_event_uptime_ms = evt.uptime_ms;
}

void clearActiveAnomalyTracking() {
    g_state.alert_active            = false;
    g_state.active_anomaly_frames   = 0;
    g_state.active_anomaly_peak_mse = 0.0f;
}

} // namespace

void blackboxInit() {
    memset(g_event_ring, 0, sizeof(g_event_ring));
    memset(&g_state, 0, sizeof(g_state));

    g_ring_head         = 0;
    g_ring_count        = 0;
    g_next_seq          = 1;
    g_prev_sensor_fault = false;

    g_state.operating_status           = SYS_STATUS_BOOTING;
    g_state.frozen_threshold           = AI_ANOMALY_THRESHOLD;
    g_state.alert_active               = false;
    g_state.active_anomaly_frames      = 0;
    g_state.active_anomaly_peak_mse    = 0.0f;
    g_state.has_last_anomaly           = false;
    g_state.has_last_sensor_fault      = false;
    g_state.total_anomaly_count        = 0;
    g_state.total_anomaly_frames       = 0;
    g_state.total_sensor_fault_count   = 0;
    g_state.total_inference_count      = 0;
    g_state.last_event_uptime_ms       = 0;
    g_state.boot_time_ms               = millis();
    g_state.persistent_storage_enabled = false;

    SensorSnapshot empty_snap = {};
    empty_snap.temperature_c = NAN;
    empty_snap.vibration_g   = NAN;
    empty_snap.voltage_v     = NAN;
    empty_snap.current_a     = NAN;

    AiInferenceResult empty_ai = {};
    empty_ai.classification        = AI_CLASS_UNKNOWN;
    empty_ai.alert_state           = AI_ALERT_NONE;
    empty_ai.mse                   = NAN;
    empty_ai.threshold             = AI_ANOMALY_THRESHOLD;
    empty_ai.primary_error_feature = 255;

    blackboxRecordEvent(EVENT_BOOT, empty_snap, empty_ai);
}

void blackboxRecordEvent(BlackBoxEventType type,
                         const SensorSnapshot& snap,
                         const AiInferenceResult& ai_res) {
    BlackBoxEvent evt = {};
    evt.seq_id                = g_next_seq++;
    evt.type                  = type;
    evt.uptime_ms             = blackboxGetUptimeMs();
    evt.temperature_c         = (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) ? snap.temperature_c : NAN;
    evt.vibration_g           = (snap.valid_flags & SENSOR_FLAG_VIB_VALID)  ? snap.vibration_g   : NAN;
    evt.voltage_v             = (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) ? snap.voltage_v     : NAN;
    evt.current_a             = (snap.valid_flags & SENSOR_FLAG_CURR_VALID) ? snap.current_a     : NAN;
    evt.mse                   = ai_res.valid ? ai_res.mse : NAN;
    evt.ai_class              = ai_res.classification;
    evt.sensor_valid_flags    = snap.valid_flags;
    evt.primary_error_feature = ai_res.primary_error_feature;

    pushEventToRing(evt);

    if (type == EVENT_AI_ANOMALY) {
        g_state.has_last_anomaly = true;
        g_state.last_anomaly     = evt;
    } else if (type == EVENT_SENSOR_FAULT) {
        g_state.has_last_sensor_fault = true;
        g_state.last_sensor_fault     = evt;
    }
}

bool blackboxProcessCycle(const SensorSnapshot& snap, const AiInferenceResult& ai_res) {
    g_state.latest_sensors = snap;
    g_state.latest_ai      = ai_res;

    const bool sensors_ok = validateSensorData(snap);

    // 1. Sensor fault / recovery handling (never misclassified as AI anomaly)
    if (!sensors_ok) {
        g_state.operating_status = SYS_STATUS_SENSOR_FAULT;
        clearActiveAnomalyTracking();

        if (!g_prev_sensor_fault) {
            g_state.total_sensor_fault_count++;
            blackboxRecordEvent(EVENT_SENSOR_FAULT, snap, ai_res);
            BB_LOGF("[BB] SENSOR FAULT #%lu (flags=0x%02X, T=%s, Vb=%s, V=%s)\n",
                    static_cast<unsigned long>(g_state.total_sensor_fault_count),
                    snap.valid_flags,
                    sensorErrorToString(snap.temp_err),
                    sensorErrorToString(snap.vib_err),
                    sensorErrorToString(snap.volt_err));
            g_prev_sensor_fault = true;
        }
        return false;
    }

    if (g_prev_sensor_fault) {
        blackboxRecordEvent(EVENT_SENSOR_RECOVERY, snap, ai_res);
        BB_LOGLN("[BB] Required sensors recovered.");
        g_prev_sensor_fault = false;
    }

    // 2. AI execution error handling (never leaves stale anomaly alert state)
    if (!ai_res.valid || ai_res.classification == AI_CLASS_ERROR ||
        ai_res.classification == AI_CLASS_SKIPPED_INVALID_SENSOR) {
        g_state.operating_status = SYS_STATUS_AI_FAULT;
        clearActiveAnomalyTracking();
        return false;
    }

    g_state.total_inference_count++;

    // 3. Raw AI anomaly vs. alert onset, persistent anomaly, and recovery
    if (ai_res.raw_anomaly) {
        g_state.total_anomaly_frames++;

        if (ai_res.alert_triggered) {
            g_state.operating_status = SYS_STATUS_ANOMALY;

            if (!g_state.alert_active) {
                // Transition: NORMAL/PENDING -> CONFIRMED ANOMALY ONSET
                g_state.alert_active            = true;
                g_state.active_anomaly_frames   = 1;
                g_state.active_anomaly_peak_mse = ai_res.mse;
                g_state.total_anomaly_count++;

                blackboxRecordEvent(EVENT_AI_ANOMALY, snap, ai_res);
                BB_LOGF("[BB] ANOMALY ONSET #%lu | MSE=%.6f > %.6f | Primary=%s\n",
                        static_cast<unsigned long>(g_state.total_anomaly_count),
                        ai_res.mse,
                        ai_res.threshold,
                        aiFeatureIndexToName(ai_res.primary_error_feature));
                return true; // Dispatch immediate high-priority BLE alert
            }

            // Persistent anomaly: update live peak tracking without duplicate ring entries
            g_state.active_anomaly_frames++;
            if (ai_res.mse > g_state.active_anomaly_peak_mse) {
                g_state.active_anomaly_peak_mse = ai_res.mse;
            }
            return false;
        }

        // Raw anomaly below consecutive confirmation threshold
        g_state.operating_status = SYS_STATUS_ANOMALY_PENDING;
        return false;
    }

    // 4. Normal classification: check for recovery from an active confirmed anomaly
    g_state.operating_status = SYS_STATUS_NORMAL;
    if (g_state.alert_active) {
        blackboxRecordEvent(EVENT_AI_RECOVERY, snap, ai_res);
        BB_LOGF("[BB] ANOMALY RECOVERED after %lu frames (peak MSE=%.6f).\n",
                static_cast<unsigned long>(g_state.active_anomaly_frames),
                g_state.active_anomaly_peak_mse);
        clearActiveAnomalyTracking();
    }

    return false;
}

const BlackBoxState& blackboxGetState() {
    return g_state;
}

uint8_t blackboxGetEventCount() {
    return g_ring_count;
}

uint8_t blackboxGetEventCapacity() {
    return static_cast<uint8_t>(BLACKBOX_EVENT_CAPACITY);
}

bool blackboxGetRecentEvent(uint8_t reverse_idx, BlackBoxEvent* out_event) {
    if (!out_event || g_ring_count == 0 || reverse_idx >= g_ring_count) {
        return false;
    }
    const uint16_t cap = static_cast<uint16_t>(BLACKBOX_EVENT_CAPACITY);
    const uint16_t idx = static_cast<uint16_t>(
        (static_cast<uint16_t>(g_ring_head) + cap - 1U - static_cast<uint16_t>(reverse_idx)) % cap
    );
    *out_event = g_event_ring[idx];
    return true;
}

bool blackboxGetLastAnomaly(BlackBoxEvent* out_event) {
    if (!out_event || !g_state.has_last_anomaly) {
        return false;
    }
    *out_event = g_state.last_anomaly;
    return true;
}

bool blackboxGetLastSensorFault(BlackBoxEvent* out_event) {
    if (!out_event || !g_state.has_last_sensor_fault) {
        return false;
    }
    *out_event = g_state.last_sensor_fault;
    return true;
}

uint32_t blackboxGetUptimeMs() {
    return static_cast<uint32_t>(millis() - g_state.boot_time_ms);
}

void blackboxFormatUptime(uint32_t uptime_ms, char* out_buf, size_t out_buf_len) {
    if (!out_buf || out_buf_len == 0) {
        return;
    }
    const uint32_t total_sec = uptime_ms / 1000UL;
    const uint32_t hours     = total_sec / 3600UL;
    const uint32_t minutes   = (total_sec % 3600UL) / 60UL;
    const uint32_t seconds   = total_sec % 60UL;

    if (hours > 0) {
        snprintf(out_buf, out_buf_len, "%luh %lum %lus",
                 static_cast<unsigned long>(hours),
                 static_cast<unsigned long>(minutes),
                 static_cast<unsigned long>(seconds));
    } else if (minutes > 0) {
        snprintf(out_buf, out_buf_len, "%lum %lus",
                 static_cast<unsigned long>(minutes),
                 static_cast<unsigned long>(seconds));
    } else {
        snprintf(out_buf, out_buf_len, "%lus",
                 static_cast<unsigned long>(seconds));
    }
}

const char* blackboxEventTypeToString(BlackBoxEventType type) {
    switch (type) {
        case EVENT_BOOT:            return "BOOT";
        case EVENT_AI_ANOMALY:      return "AI_ANOMALY";
        case EVENT_AI_RECOVERY:     return "AI_RECOVERY";
        case EVENT_SENSOR_FAULT:    return "SENSOR_FAULT";
        case EVENT_SENSOR_RECOVERY: return "SENSOR_RECOVERY";
        default:                    return "NONE";
    }
}

const char* blackboxSystemStatusToString(SystemOperatingStatus status) {
    switch (status) {
        case SYS_STATUS_BOOTING:         return "BOOTING";
        case SYS_STATUS_NORMAL:          return "NORMAL";
        case SYS_STATUS_ANOMALY_PENDING: return "ANOMALY_PENDING";
        case SYS_STATUS_ANOMALY:         return "ANOMALY";
        case SYS_STATUS_SENSOR_FAULT:    return "SENSOR_FAULT";
        case SYS_STATUS_AI_FAULT:        return "AI_FAULT";
        default:                         return "UNKNOWN";
    }
}