#include "blackbox_manager.h"

#include <Arduino.h>
#include <Preferences.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static_assert(BLACKBOX_EVENT_CAPACITY >= 1 && BLACKBOX_EVENT_CAPACITY <= 255,
              "BLACKBOX_EVENT_CAPACITY must be between 1 and 255");
static_assert(CALIBRATION_MAX_SAMPLES <= 65535,
              "CALIBRATION_MAX_SAMPLES must fit in uint16_t");

namespace {

BlackBoxEvent g_event_ring[BLACKBOX_EVENT_CAPACITY];
uint8_t       g_ring_head  = 0;
uint8_t       g_ring_count = 0;
uint32_t      g_next_seq   = 1;

BlackBoxState g_state = {};

bool g_prev_sensor_fault = false;
bool g_prev_ai_fault     = false;

float g_last_calibration_threshold = 0.0f;

Preferences g_prefs;
bool        g_prefs_opened = false;

// TinyOL calibration residual buffer (for centering baseline on real hardware)
float g_cal_residuals[CALIBRATION_MAX_SAMPLES][AI_FEATURE_COUNT] = {};

// Online Welford accumulators for 8D Latent Manifold learning during calibration
struct LatentStatsBlob {
    float mean[AI_LATENT_DIM];
    float inv_var[AI_LATENT_DIM];
    float threshold;
};
float    g_welford_mean[AI_LATENT_DIM] = {};
float    g_welford_m2[AI_LATENT_DIM]   = {};
uint16_t g_welford_n                   = 0U;
float    g_cal_temp_sum                = 0.0f;

// ============================================================================
// HELPERS
// ============================================================================

EventSeverity severityForEventType(BlackBoxEventType type) {
    switch (type) {
        case EVENT_AI_ANOMALY:
        case EVENT_AI_FAULT:
            return SEVERITY_CRITICAL;
        case EVENT_SENSOR_FAULT:
        case EVENT_TREND_RISING:
            return SEVERITY_WARNING;
        case EVENT_BOOT:
        case EVENT_AI_RECOVERY:
        case EVENT_SENSOR_RECOVERY:
        case EVENT_CALIBRATION_START:
        case EVENT_CALIBRATION_DONE:
        case EVENT_THRESHOLD_UPDATED:
        case EVENT_DEGRADED_MODE:
        default:
            return SEVERITY_INFO;
    }
}

void pushEventToRing(const BlackBoxEvent& evt) {
    if (g_ring_count >= BLACKBOX_EVENT_CAPACITY) {
        g_state.overflow_overwrite_count++;
    } else {
        g_ring_count++;
    }
    g_event_ring[g_ring_head] = evt;
    g_ring_head = static_cast<uint8_t>((g_ring_head + 1U) % BLACKBOX_EVENT_CAPACITY);
    g_state.last_event_uptime_ms = evt.uptime_ms;
}

void clearActiveAnomalyTracking() {
    g_state.alert_active                = false;
    g_state.active_anomaly_frames       = 0;
    g_state.active_anomaly_peak_mse     = 0.0f;
    g_state.active_anomaly_peak_severity = 0.0f;
    g_state.active_anomaly_peak_grade   = GRADE_NORMAL;
}

bool openPrefs(bool /*read_only*/) {
    if (!g_prefs_opened) {
        // Always open read-write so subsequent putFloat/putUInt/putBytes succeed
        g_prefs_opened = g_prefs.begin(NVS_NAMESPACE, false);
    }
    return g_prefs_opened;
}

} // namespace

// ============================================================================
// LIFECYCLE
// ============================================================================

void blackboxInit() {
    memset(g_event_ring, 0, sizeof(g_event_ring));
    memset(&g_state, 0, sizeof(g_state));

    g_ring_head         = 0;
    g_ring_count        = 0;
    g_next_seq          = 1;
    g_prev_sensor_fault = false;
    g_prev_ai_fault     = false;

    g_state.operating_status           = SYS_STATUS_BOOTING;
    g_state.frozen_threshold           = AI_ANOMALY_THRESHOLD_DEFAULT;
    g_state.threshold_from_nvs         = false;
    g_state.alert_active               = false;
    g_state.active_anomaly_frames      = 0;
    g_state.active_anomaly_peak_mse    = 0.0f;
    g_state.active_anomaly_peak_severity = 0.0f;
    g_state.active_anomaly_peak_grade  = GRADE_NORMAL;
    g_state.has_last_anomaly           = false;
    g_state.has_last_sensor_fault      = false;
    g_state.total_anomaly_count        = 0;
    g_state.total_anomaly_frames       = 0;
    g_state.total_sensor_fault_count   = 0;
    g_state.total_ai_fault_count       = 0;
    g_state.total_inference_count      = 0;
    g_state.overflow_overwrite_count   = 0;
    g_state.trend_alert_count          = 0;
    g_state.last_event_uptime_ms       = 0;
    g_state.boot_time_ms               = millis();
    g_state.persistent_storage_enabled = false;
    g_state.calibration_active         = false;
    g_state.calibration_sample_count   = 0;
    g_state.calibration_mse_sum        = 0.0f;
    g_state.calibration_mse_max        = 0.0f;

    // Try to load persisted threshold, TinyOL bias correction, Welford latent stats, and boot count from NVS
    float saved_corr[AI_FEATURE_COUNT] = {};
    if (blackboxNvsLoadBiasCorrection(saved_corr)) {
        aiInferenceSetBiasCorrection(saved_corr, true);
    }

    float saved_lat_mean[AI_LATENT_DIM] = {};
    float saved_lat_ivar[AI_LATENT_DIM] = {};
    float saved_lat_thr = 0.0f;
    if (blackboxNvsLoadLatentStats(saved_lat_mean, saved_lat_ivar, &saved_lat_thr)) {
        aiInferenceSetLatentManifold(saved_lat_mean, saved_lat_ivar, saved_lat_thr, true);
    }

    float saved_threshold = 0.0f;
    if (blackboxNvsLoadThreshold(&saved_threshold)) {
        g_state.frozen_threshold   = saved_threshold;
        g_state.threshold_from_nvs = true;
        aiInferenceSetThreshold(saved_threshold, true);
        BB_LOGF("[BB] Loaded threshold from NVS: %.6f\n", saved_threshold);
    }

    uint32_t boot_count = 0;
    blackboxNvsLoadBootCount(&boot_count);
    g_state.boot_count_nvs = boot_count;
    blackboxNvsIncrementBootCount();
    g_state.persistent_storage_enabled = g_prefs_opened;

    SensorSnapshot empty_snap = {};
    empty_snap.temperature_c = NAN;
    empty_snap.vibration_g   = NAN;
    empty_snap.accel_mag_g   = NAN;
    empty_snap.voltage_v     = NAN;
    empty_snap.current_a     = NAN;
    empty_snap.power_w       = NAN;

    AiInferenceResult empty_ai = {};
    empty_ai.classification        = AI_CLASS_UNKNOWN;
    empty_ai.alert_state           = AI_ALERT_NONE;
    empty_ai.grade                 = GRADE_NORMAL;
    empty_ai.mse                   = NAN;
    empty_ai.threshold             = g_state.frozen_threshold;
    empty_ai.primary_error_feature = 255;

    blackboxRecordEvent(EVENT_BOOT, empty_snap, empty_ai);

    BB_LOGF("[BB] Initialized: boot #%lu, threshold=%.6f (%s), NVS=%s\n",
            static_cast<unsigned long>(g_state.boot_count_nvs),
            g_state.frozen_threshold,
            g_state.threshold_from_nvs ? "NVS" : "default",
            g_state.persistent_storage_enabled ? "OK" : "unavailable");
}

// ============================================================================
// EVENT RECORDING
// ============================================================================

void blackboxRecordEvent(BlackBoxEventType type,
                         const SensorSnapshot& snap,
                         const AiInferenceResult& ai_res) {
    BlackBoxEvent evt = {};
    evt.seq_id                  = g_next_seq++;
    evt.type                    = type;
    evt.severity                = severityForEventType(type);
    evt.uptime_ms               = blackboxGetUptimeMs();
    evt.temperature_c           = (snap.valid_flags & SENSOR_FLAG_TEMP_VALID)  ? snap.temperature_c : NAN;
    evt.vibration_g             = (snap.valid_flags & SENSOR_FLAG_VIB_VALID)   ? snap.vibration_g   : NAN;
    evt.accel_mag_g             = (snap.valid_flags & SENSOR_FLAG_ACCEL_VALID) ? snap.accel_mag_g   : NAN;
    evt.voltage_v               = (snap.valid_flags & SENSOR_FLAG_VOLT_VALID)  ? snap.voltage_v     : NAN;
    evt.current_a               = (snap.valid_flags & SENSOR_FLAG_CURR_VALID)  ? snap.current_a     : NAN;
    evt.power_w                 = (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) &&
                                  (snap.valid_flags & SENSOR_FLAG_CURR_VALID)  ? snap.power_w       : NAN;
    evt.mse                     = ai_res.valid ? ai_res.mse       : NAN;
    evt.mse_ratio               = ai_res.valid ? ai_res.mse_ratio : NAN;
    evt.severity_score          = ai_res.valid ? ai_res.severity_score : 0.0f;
    evt.ai_class                = ai_res.classification;
    evt.grade                   = ai_res.grade;
    evt.trend                   = ai_res.trend;
    evt.sensor_valid_flags      = snap.valid_flags;
    evt.primary_error_feature   = ai_res.primary_error_feature;
    evt.secondary_error_feature = ai_res.secondary_error_feature;
    evt.out_of_range_mask       = ai_res.out_of_range_mask;

    pushEventToRing(evt);

    if (type == EVENT_AI_ANOMALY) {
        g_state.has_last_anomaly = true;
        g_state.last_anomaly     = evt;
    } else if (type == EVENT_SENSOR_FAULT) {
        g_state.has_last_sensor_fault = true;
        g_state.last_sensor_fault     = evt;
    }
}

// ============================================================================
// PROCESS CYCLE
// ============================================================================

bool blackboxProcessCycle(const SensorSnapshot& snap, const AiInferenceResult& ai_res) {
    g_state.latest_sensors = snap;
    g_state.latest_ai      = ai_res;
    g_state.frozen_threshold = ai_res.threshold;

    const bool sensors_ok = validateSensorData(snap);
    const bool degraded   = !sensors_ok && validateSensorDataMinimum(snap);

    // --- 1. Sensor fault handling ---
    if (!sensors_ok && !degraded) {
        g_state.operating_status = SYS_STATUS_SENSOR_FAULT;
        clearActiveAnomalyTracking();

        if (!g_prev_sensor_fault) {
            g_state.total_sensor_fault_count++;
            blackboxRecordEvent(EVENT_SENSOR_FAULT, snap, ai_res);
            BB_LOGF("[BB] SENSOR FAULT #%lu (flags=0x%02X)\n",
                    static_cast<unsigned long>(g_state.total_sensor_fault_count),
                    snap.valid_flags);
            g_prev_sensor_fault = true;
        }
        return false;
    }

    // Degraded mode: minimum 3 features valid but not all 5 (e.g. no current sensor)
    static bool s_logged_degraded = false;
    if (degraded) {
        g_state.operating_status = SYS_STATUS_DEGRADED;
        if (!s_logged_degraded) {
            s_logged_degraded = true;
            BB_LOGF("[BB] Running in DEGRADED mode (%u/5 features valid).\n",
                    static_cast<unsigned int>(countValidFeatures(snap)));
        }
    } else {
        s_logged_degraded = false;
    }

    if (g_prev_sensor_fault) {
        blackboxRecordEvent(EVENT_SENSOR_RECOVERY, snap, ai_res);
        BB_LOGLN("[BB] Sensors recovered.");
        g_prev_sensor_fault = false;
    }

    // --- 2. AI fault handling ---
    if (!ai_res.valid || ai_res.classification == AI_CLASS_ERROR ||
        ai_res.classification == AI_CLASS_SKIPPED_INVALID_SENSOR) {
        if (!degraded) g_state.operating_status = SYS_STATUS_AI_FAULT;
        clearActiveAnomalyTracking();

        if (!g_prev_ai_fault) {
            g_state.total_ai_fault_count++;
            blackboxRecordEvent(EVENT_AI_FAULT, snap, ai_res);
            BB_LOGF("[BB] AI FAULT #%lu (class=%s)\n",
                    static_cast<unsigned long>(g_state.total_ai_fault_count),
                    aiClassificationToString(ai_res.classification));
            g_prev_ai_fault = true;
        }
        return false;
    }

    g_prev_ai_fault = false;
    g_state.total_inference_count++;

    // --- 3. Calibration mode feeding ---
    if (g_state.calibration_active && ai_res.valid) {
        bool cal_done = blackboxFeedCalibrationSample(ai_res.mse);
        if (cal_done) {
            BB_LOGF("[BB] Calibration complete: threshold=%.6f\n",
                    g_last_calibration_threshold);
        }
        // During calibration, do not process anomaly FSM
        g_state.operating_status = SYS_STATUS_CALIBRATING;
        return false;
    }

    // --- 4. Trend rising alert ---
    const TrendReport& trend = aiTrendGetLastReport();
    static bool s_trend_event_logged = false;
    if (trend.direction == TREND_RISING && trend.roc_spike_detected &&
        ai_res.raw_anomaly) {
        // Log a rising trend event (once per trend episode)
        if (!s_trend_event_logged) {
            g_state.trend_alert_count++;
            blackboxRecordEvent(EVENT_TREND_RISING, snap, ai_res);
            s_trend_event_logged = true;
            BB_LOGF("[BB] TREND RISING detected: slope=%.4f, spike=%.4f\n",
                    trend.mse_slope, trend.roc_last);
        }
    } else if (trend.direction != TREND_RISING) {
        // Reset trend event latch once trend resolves
        s_trend_event_logged = false;
    }

    // --- 5. Anomaly / normal FSM ---
    if (ai_res.raw_anomaly) {
        g_state.total_anomaly_frames++;

        if (ai_res.alert_triggered) {
            // Set status based on trend
            g_state.operating_status = (trend.direction == TREND_RISING)
                ? SYS_STATUS_ANOMALY_RISING
                : SYS_STATUS_ANOMALY;

            if (!g_state.alert_active) {
                // Transition: NORMAL/PENDING -> CONFIRMED ANOMALY ONSET
                g_state.alert_active                = true;
                g_state.active_anomaly_frames       = 1;
                g_state.active_anomaly_peak_mse     = ai_res.mse;
                g_state.active_anomaly_peak_severity = ai_res.severity_score;
                g_state.active_anomaly_peak_grade   = ai_res.grade;
                g_state.total_anomaly_count++;

                blackboxRecordEvent(EVENT_AI_ANOMALY, snap, ai_res);
                BB_LOGF("[BB] ANOMALY #%lu ONSET | MSE=%.6f (%.2fx) | Grade=%s | Score=%.1f | Primary=%s\n",
                        static_cast<unsigned long>(g_state.total_anomaly_count),
                        ai_res.mse, ai_res.mse_ratio,
                        aiGradeToString(ai_res.grade),
                        ai_res.severity_score,
                        aiFeatureIndexToName(ai_res.primary_error_feature));
                return true; // Trigger immediate BLE alert
            }

            // Persistent anomaly: update peak tracking
            g_state.active_anomaly_frames++;
            if (ai_res.mse > g_state.active_anomaly_peak_mse) {
                g_state.active_anomaly_peak_mse = ai_res.mse;
            }
            if (ai_res.severity_score > g_state.active_anomaly_peak_severity) {
                g_state.active_anomaly_peak_severity = ai_res.severity_score;
            }
            if (ai_res.grade > g_state.active_anomaly_peak_grade) {
                g_state.active_anomaly_peak_grade = ai_res.grade;
            }
            return false;
        }

        // Raw anomaly below consecutive threshold
        g_state.operating_status = SYS_STATUS_ANOMALY_PENDING;
        return false;
    }

    // --- 6. Normal: check for recovery ---
    g_state.operating_status = degraded ? SYS_STATUS_DEGRADED : SYS_STATUS_NORMAL;

    if (g_state.alert_active) {
        blackboxRecordEvent(EVENT_AI_RECOVERY, snap, ai_res);
        BB_LOGF("[BB] RECOVERED after %lu frames | peak MSE=%.6f | peak grade=%s\n",
                static_cast<unsigned long>(g_state.active_anomaly_frames),
                g_state.active_anomaly_peak_mse,
                aiGradeToString(g_state.active_anomaly_peak_grade));
        clearActiveAnomalyTracking();
        aiTrendReset(); // Clear trend window on recovery to avoid false rising slope
    }

    return false;
}

// ============================================================================
// CALIBRATION
// ============================================================================

bool blackboxStartCalibration() {
    if (g_state.calibration_active) return false;

    aiInferenceClearBiasCorrection();
    aiInferenceClearLatentManifold();
    aiPrognosticsReset();
    memset(g_cal_residuals, 0, sizeof(g_cal_residuals));
    memset(g_welford_mean, 0, sizeof(g_welford_mean));
    memset(g_welford_m2, 0, sizeof(g_welford_m2));
    g_welford_n                      = 0U;
    g_cal_temp_sum                   = 0.0f;
    g_state.calibration_active       = true;
    g_state.calibration_sample_count = 0;
    g_state.calibration_mse_sum      = 0.0f;
    g_state.calibration_mse_max      = 0.0f;
    g_state.operating_status         = SYS_STATUS_CALIBRATING;
    g_last_calibration_threshold     = 0.0f;

    SensorSnapshot empty_snap = {};
    AiInferenceResult empty_ai = {};
    empty_ai.classification = AI_CLASS_UNKNOWN;
    blackboxRecordEvent(EVENT_CALIBRATION_START, empty_snap, empty_ai);

    BB_LOGF("[BB] Calibration started — collecting %d samples.\n", CALIBRATION_MIN_SAMPLES);
    return true;
}

bool blackboxFeedCalibrationSample(float mse) {
    if (!g_state.calibration_active || !isfinite(mse) || mse < 0.0f) return false;

    const uint16_t idx = g_state.calibration_sample_count;
    const AiInferenceResult& last_ai = aiInferenceGetLastResult();
    if (idx < CALIBRATION_MAX_SAMPLES) {
        g_state.calibration_mse_values[idx] = mse;
        for (int f = 0; f < AI_FEATURE_COUNT; ++f) {
            g_cal_residuals[idx][f] = last_ai.valid
                ? (last_ai.input_norm[f] - last_ai.output_norm[f])
                : 0.0f;
        }
        // Online Welford mean & variance update on 8D bottleneck latent vector
        if (last_ai.valid) {
            g_welford_n++;
            const float fn = static_cast<float>(g_welford_n);
            for (int d = 0; d < AI_LATENT_DIM; ++d) {
                const float z     = last_ai.latent_z[d];
                const float delta = z - g_welford_mean[d];
                g_welford_mean[d] += delta / fn;
                const float delta2 = z - g_welford_mean[d];
                g_welford_m2[d]   += delta * delta2;
            }
            if (g_state.latest_sensors.valid_flags & SENSOR_FLAG_TEMP_VALID) {
                g_cal_temp_sum += g_state.latest_sensors.temperature_c;
            }
        }
    }
    g_state.calibration_sample_count++;
    g_state.calibration_mse_sum += mse;
    if (mse > g_state.calibration_mse_max) {
        g_state.calibration_mse_max = mse;
    }

    // Check if we have enough samples
    if (g_state.calibration_sample_count < CALIBRATION_MIN_SAMPLES) {
        return false;
    }

    const uint16_t n = (g_state.calibration_sample_count < CALIBRATION_MAX_SAMPLES)
        ? g_state.calibration_sample_count : CALIBRATION_MAX_SAMPLES;

    // TinyOL residual bias adaptation: compute mean per-feature residual on baseline
    float mean_corr[AI_FEATURE_COUNT] = {};
    for (uint16_t k = 0; k < n; ++k) {
        for (int f = 0; f < AI_FEATURE_COUNT; ++f) {
            mean_corr[f] += g_cal_residuals[k][f];
        }
    }
    for (int f = 0; f < AI_FEATURE_COUNT; ++f) {
        mean_corr[f] /= static_cast<float>(n);
    }

    // Recompute centered MSEs for threshold percentile
    float sorted[CALIBRATION_MAX_SAMPLES];
    for (uint16_t k = 0; k < n; ++k) {
        float sq_sum = 0.0f;
        for (int f = 0; f < AI_FEATURE_COUNT; ++f) {
            const float d = g_cal_residuals[k][f] - mean_corr[f];
            sq_sum += d * d;
        }
        sorted[k] = sq_sum / static_cast<float>(AI_FEATURE_COUNT);
    }

    for (uint16_t i = 1; i < n; ++i) {
        const float key = sorted[i];
        uint16_t j = i;
        while (j > 0 && sorted[j - 1] > key) {
            sorted[j] = sorted[j - 1];
            j--;
        }
        sorted[j] = key;
    }

    // Percentile index
    const float pct_idx   = (CALIBRATION_PERCENTILE / 100.0f) * static_cast<float>(n - 1);
    const uint16_t lo_idx = static_cast<uint16_t>(pct_idx);
    const uint16_t hi_idx = (lo_idx + 1 < n) ? lo_idx + 1 : lo_idx;
    const float    frac   = pct_idx - static_cast<float>(lo_idx);
    const float    pct_mse = sorted[lo_idx] + frac * (sorted[hi_idx] - sorted[lo_idx]);

    // Apply safety multiplier
    const float new_threshold = pct_mse * CALIBRATION_SAFETY_MULTIPLIER;
    const float clamped       = aiInferenceSetThreshold(new_threshold, false);
    aiInferenceSetBiasCorrection(mean_corr, false);

    // Finalize Welford 8D latent Mahalanobis stats and Kalman temp baseline
    if (g_welford_n >= 10U) {
        float lat_ivar[AI_LATENT_DIM]{};
        for (int d = 0; d < AI_LATENT_DIM; ++d) {
            float var = g_welford_m2[d] / static_cast<float>(g_welford_n - 1U);
            if (var < 0.0025f) var = 0.0025f;  // min std = 0.05 prevents noise explosion
            lat_ivar[d] = 1.0f / var;
        }
        const float lat_thr = 3.5f;
        aiInferenceSetLatentManifold(g_welford_mean, lat_ivar, lat_thr, false);
        blackboxNvsSaveLatentStats(g_welford_mean, lat_ivar, lat_thr);
        if (g_cal_temp_sum > 0.0f) {
            aiPrognosticsSetBaselines(g_cal_temp_sum / static_cast<float>(g_welford_n), true);
        }
    }
    aiTrendReset();

    g_last_calibration_threshold = clamped;
    g_state.frozen_threshold     = clamped;
    g_state.calibration_active   = false;
    g_state.operating_status     = SYS_STATUS_NORMAL;

    // Persist threshold and TinyOL bias correction to NVS
    if (blackboxNvsSaveThreshold(clamped)) {
        g_state.threshold_from_nvs = true;
        BB_LOGF("[BB] Threshold saved to NVS: %.6f\n", clamped);
    }
    blackboxNvsSaveBiasCorrection(mean_corr);

    SensorSnapshot empty_snap = {};
    AiInferenceResult result_ai = {};
    result_ai.classification = AI_CLASS_UNKNOWN;
    blackboxRecordEvent(EVENT_CALIBRATION_DONE, empty_snap, result_ai);

    BB_LOGF("[BB] Calibration done: n=%u, pct99.5=%.6f, threshold=%.6f\n",
            static_cast<unsigned int>(n), pct_mse, clamped);
    return true;
}

void blackboxAbortCalibration() {
    if (!g_state.calibration_active) return;
    g_state.calibration_active       = false;
    g_state.calibration_sample_count = 0;
    g_state.operating_status         = SYS_STATUS_NORMAL;
    float saved_corr[AI_FEATURE_COUNT] = {};
    if (blackboxNvsLoadBiasCorrection(saved_corr)) {
        aiInferenceSetBiasCorrection(saved_corr, true);
    }
    float saved_lat_mean[AI_LATENT_DIM] = {};
    float saved_lat_ivar[AI_LATENT_DIM] = {};
    float saved_lat_thr = 0.0f;
    if (blackboxNvsLoadLatentStats(saved_lat_mean, saved_lat_ivar, &saved_lat_thr)) {
        aiInferenceSetLatentManifold(saved_lat_mean, saved_lat_ivar, saved_lat_thr, true);
    }
    BB_LOGLN("[BB] Calibration aborted.");
}

float blackboxGetCalibrationResult() {
    return g_last_calibration_threshold;
}

// ============================================================================
// NVS PERSISTENCE
// ============================================================================

bool blackboxNvsLoadThreshold(float* out_threshold) {
    if (!out_threshold) return false;
    if (!openPrefs(true)) return false;
    if (!g_prefs.isKey(NVS_KEY_THRESHOLD)) return false;

    const float stored = g_prefs.getFloat(NVS_KEY_THRESHOLD, 0.0f);
    if (stored < AI_ANOMALY_THRESHOLD_MIN || stored > AI_ANOMALY_THRESHOLD_MAX) {
        return false;
    }
    *out_threshold = stored;
    return true;
}

bool blackboxNvsSaveThreshold(float threshold) {
    if (!openPrefs(false)) return false;
    g_prefs.putFloat(NVS_KEY_THRESHOLD, threshold);
    return true;
}

bool blackboxNvsLoadBiasCorrection(float* out_corr) {
    if (!out_corr) return false;
    if (!openPrefs(true)) return false;
    if (!g_prefs.isKey(NVS_KEY_BIAS_CORR)) return false;
    const size_t expected = sizeof(float) * AI_FEATURE_COUNT;
    const size_t got = g_prefs.getBytes(NVS_KEY_BIAS_CORR, out_corr, expected);
    if (got != expected) return false;
    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        if (!isfinite(out_corr[i]) || out_corr[i] < -6.0f || out_corr[i] > 6.0f) {
            return false;
        }
    }
    return true;
}

bool blackboxNvsSaveBiasCorrection(const float* corr) {
    if (!corr) return false;
    if (!openPrefs(false)) return false;
    const size_t nbytes = sizeof(float) * AI_FEATURE_COUNT;
    return g_prefs.putBytes(NVS_KEY_BIAS_CORR, corr, nbytes) == nbytes;
}

bool blackboxNvsLoadLatentStats(float* out_mean, float* out_inv_var, float* out_thr) {
    if (!out_mean || !out_inv_var || !out_thr) return false;
    if (!openPrefs(true)) return false;
    if (!g_prefs.isKey(NVS_KEY_LATENT_STATS)) return false;
    LatentStatsBlob blob{};
    const size_t got = g_prefs.getBytes(NVS_KEY_LATENT_STATS, &blob, sizeof(blob));
    if (got != sizeof(blob)) return false;
    if (!isfinite(blob.threshold) || blob.threshold < 2.0f) return false;
    for (int d = 0; d < AI_LATENT_DIM; ++d) {
        if (!isfinite(blob.mean[d]) || !isfinite(blob.inv_var[d]) || blob.inv_var[d] <= 0.0f) {
            return false;
        }
    }
    memcpy(out_mean, blob.mean, sizeof(blob.mean));
    memcpy(out_inv_var, blob.inv_var, sizeof(blob.inv_var));
    *out_thr = blob.threshold;
    return true;
}

bool blackboxNvsSaveLatentStats(const float* mean, const float* inv_var, float thr) {
    if (!mean || !inv_var || !isfinite(thr)) return false;
    if (!openPrefs(false)) return false;
    LatentStatsBlob blob{};
    memcpy(blob.mean, mean, sizeof(blob.mean));
    memcpy(blob.inv_var, inv_var, sizeof(blob.inv_var));
    blob.threshold = thr;
    return g_prefs.putBytes(NVS_KEY_LATENT_STATS, &blob, sizeof(blob)) == sizeof(blob);
}

bool blackboxNvsLoadBootCount(uint32_t* out_count) {
    if (!out_count) return false;
    if (!openPrefs(true)) return false;
    *out_count = g_prefs.getUInt(NVS_KEY_BOOT_COUNT, 0);
    return true;
}

bool blackboxNvsIncrementBootCount() {
    if (!openPrefs(false)) return false;
    const uint32_t current = g_prefs.getUInt(NVS_KEY_BOOT_COUNT, 0);
    g_prefs.putUInt(NVS_KEY_BOOT_COUNT, current + 1);
    return true;
}

// ============================================================================
// QUERIES
// ============================================================================

const BlackBoxState& blackboxGetState() { return g_state; }

uint8_t blackboxGetEventCount()    { return g_ring_count; }
uint8_t blackboxGetEventCapacity() { return static_cast<uint8_t>(BLACKBOX_EVENT_CAPACITY); }

bool blackboxGetRecentEvent(uint8_t reverse_idx, BlackBoxEvent* out_event) {
    if (!out_event || g_ring_count == 0 || reverse_idx >= g_ring_count) return false;
    const uint16_t cap = static_cast<uint16_t>(BLACKBOX_EVENT_CAPACITY);
    const uint16_t idx = static_cast<uint16_t>(
        (static_cast<uint16_t>(g_ring_head) + cap - 1U - static_cast<uint16_t>(reverse_idx)) % cap
    );
    *out_event = g_event_ring[idx];
    return true;
}

bool blackboxGetLastAnomaly(BlackBoxEvent* out_event) {
    if (!out_event || !g_state.has_last_anomaly) return false;
    *out_event = g_state.last_anomaly;
    return true;
}

bool blackboxGetLastSensorFault(BlackBoxEvent* out_event) {
    if (!out_event || !g_state.has_last_sensor_fault) return false;
    *out_event = g_state.last_sensor_fault;
    return true;
}

uint32_t blackboxGetUptimeMs() {
    return static_cast<uint32_t>(millis() - g_state.boot_time_ms);
}

void blackboxFormatUptime(uint32_t uptime_ms, char* out_buf, size_t out_buf_len) {
    if (!out_buf || out_buf_len == 0) return;
    const uint32_t total_sec = uptime_ms / 1000UL;
    const uint32_t hours   = total_sec / 3600UL;
    const uint32_t minutes = (total_sec % 3600UL) / 60UL;
    const uint32_t seconds = total_sec % 60UL;

    if (hours > 0) {
        snprintf(out_buf, out_buf_len, "%luh%lum%lus",
                 static_cast<unsigned long>(hours),
                 static_cast<unsigned long>(minutes),
                 static_cast<unsigned long>(seconds));
    } else if (minutes > 0) {
        snprintf(out_buf, out_buf_len, "%lum%lus",
                 static_cast<unsigned long>(minutes),
                 static_cast<unsigned long>(seconds));
    } else {
        snprintf(out_buf, out_buf_len, "%lus",
                 static_cast<unsigned long>(seconds));
    }
}

// ============================================================================
// STRING HELPERS
// ============================================================================

const char* blackboxEventTypeToString(BlackBoxEventType type) {
    switch (type) {
        case EVENT_BOOT:               return "BOOT";
        case EVENT_AI_ANOMALY:         return "AI_ANOMALY";
        case EVENT_AI_RECOVERY:        return "AI_RECOVERY";
        case EVENT_SENSOR_FAULT:       return "SENSOR_FAULT";
        case EVENT_SENSOR_RECOVERY:    return "SENSOR_RECOVERY";
        case EVENT_AI_FAULT:           return "AI_FAULT";
        case EVENT_CALIBRATION_START:  return "CAL_START";
        case EVENT_CALIBRATION_DONE:   return "CAL_DONE";
        case EVENT_THRESHOLD_UPDATED:  return "THRESH_UPDATED";
        case EVENT_TREND_RISING:       return "TREND_RISING";
        case EVENT_DEGRADED_MODE:      return "DEGRADED";
        default:                       return "NONE";
    }
}

const char* blackboxSeverityToString(EventSeverity sev) {
    switch (sev) {
        case SEVERITY_CRITICAL: return "CRIT";
        case SEVERITY_WARNING:  return "WARN";
        case SEVERITY_INFO:
        default:                return "INFO";
    }
}

const char* blackboxSystemStatusToString(SystemOperatingStatus status) {
    switch (status) {
        case SYS_STATUS_BOOTING:         return "BOOTING";
        case SYS_STATUS_CALIBRATING:     return "CALIBRATING";
        case SYS_STATUS_NORMAL:          return "NORMAL";
        case SYS_STATUS_ANOMALY_PENDING: return "ANOMALY_PENDING";
        case SYS_STATUS_ANOMALY:         return "ANOMALY";
        case SYS_STATUS_ANOMALY_RISING:  return "ANOMALY_RISING";
        case SYS_STATUS_SENSOR_FAULT:    return "SENSOR_FAULT";
        case SYS_STATUS_AI_FAULT:        return "AI_FAULT";
        case SYS_STATUS_DEGRADED:        return "DEGRADED";
        default:                         return "UNKNOWN";
    }
}
