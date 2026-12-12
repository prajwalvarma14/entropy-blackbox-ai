#include "ai_inference.h"

#include <Arduino.h>
#include <math.h>
#include <string.h>

#include "model_data_v2.h"
#include "scaler_v2.h"

// ============================================================================
// RUNTIME SCALER STATE (defined here, declared extern in scaler_v2.h)
// ============================================================================
float g_calibrated_scaler_min[kScalerFeatureCount]   = {};
float g_calibrated_scaler_range[kScalerFeatureCount] = {};
bool  g_scaler_calibrated = false;

// ============================================================================
// COMPILE-TIME ASSERTIONS
// ============================================================================
static_assert(AI_FEATURE_COUNT == kScalerFeatureCount,
              "AI_FEATURE_COUNT must match kScalerFeatureCount in scaler_v2.h");
static_assert(AI_FEATURE_COUNT == 5,
              "This build requires a 5-feature model");
static_assert(AI_LATENT_DIM == kAiLatentDim,
              "AI_LATENT_DIM must match kAiLatentDim in model_data_v2.h");
static_assert(AI_FAULT_CLASS_COUNT == kClfOutputDim,
              "AI_FAULT_CLASS_COUNT must match kClfOutputDim in model_data_v2.h");
static_assert(AI_ALERT_CONSECUTIVE_COUNT >= 1,
              "AI_ALERT_CONSECUTIVE_COUNT must be at least 1");

namespace {

AiModelInfo       g_model_info  = {};
AiInferenceResult g_last_result = {};
uint32_t          g_consecutive_anomalies = 0;

// TinyOL residual bias adaptation (centers model reconstruction on real-hardware baseline)
float g_bias_corr[AI_FEATURE_COUNT] = {};
bool  g_bias_corr_active = false;

// Online Welford Latent Manifold calibration (overrides factory kAiLatent* when calibrated)
float g_lat_mean[AI_LATENT_DIM]    = {};
float g_lat_inv_var[AI_LATENT_DIM] = {};
float g_lat_threshold              = kAiLatentThreshold;
bool  g_lat_calibrated             = false;

// Causal slow EWMA trackers for spatio-temporal classifier features [8..9]
bool  g_ema_initialized = false;
float g_ema_temp_norm   = 0.0f;
float g_ema_volt_norm   = 0.0f;
constexpr float kEmaAlphaSlow = 0.08f;

// ============================================================================
// HELPERS
// ============================================================================

inline bool isFiniteFloat(float v) {
    return !isnan(v) && !isinf(v);
}

void resetResultFields(AiInferenceResult& res, AiClassification cls) {
    memset(&res, 0, sizeof(res));
    res.classification        = cls;
    res.alert_state           = AI_ALERT_NONE;
    res.grade                 = GRADE_NORMAL;
    res.trend                 = TREND_STABLE;
    res.valid                 = false;
    res.raw_anomaly           = false;
    res.alert_triggered       = false;
    res.alert_onset           = false;
    res.mse                   = NAN;
    res.threshold             = g_model_info.threshold;
    res.confidence            = 0.0f;
    res.severity_score        = 0.0f;
    res.mse_ratio             = 0.0f;
    res.inference_time_us     = 0;
    res.consecutive_anomalies = 0;
    res.timestamp_ms          = millis();
    res.primary_error_feature   = 255;
    res.secondary_error_feature = 255;
    res.out_of_range_mask       = 0;
    res.latent_distance         = 0.0f;
    res.predicted_fault         = FAULT_NORMAL;
    res.predicted_fault_conf    = 0.0f;
    res.ensemble_score          = 0.0f;
    res.prognosis.limiting_domain = "none";
    res.prognosis.ttf_temp_sec    = NAN;
    res.prognosis.ttf_volt_sec    = NAN;
    res.prognosis.ttf_vib_sec     = NAN;
    res.prognosis.ttf_mse_sec     = NAN;
    res.prognosis.ttf_min_sec     = NAN;
}

int8_t quantizeToInt8(float value, float scale, int32_t zero_point) {
    int32_t q = static_cast<int32_t>(lroundf(value / scale)) + zero_point;
    if (q < -128) q = -128;
    if (q >  127) q =  127;
    return static_cast<int8_t>(q);
}

float dequantizeFromInt8(int8_t q_val, float scale, int32_t zero_point) {
    return static_cast<float>(static_cast<int32_t>(q_val) - zero_point) * scale;
}

float computeLatentMahalanobis(const int8_t* latent_q, float* out_z) {
    const float* mu   = g_lat_calibrated ? g_lat_mean    : kAiLatentMean;
    const float* ivar = g_lat_calibrated ? g_lat_inv_var : kAiLatentInvVar;
    float d2_sum = 0.0f;
    for (int d = 0; d < AI_LATENT_DIM; ++d) {
        const float z = dequantizeFromInt8(latent_q[d], kAiLatentScale, kAiLatentZeroPoint);
        out_z[d] = z;
        const float diff = z - mu[d];
        d2_sum += diff * diff * ivar[d];
    }
    return d2_sum / static_cast<float>(AI_LATENT_DIM);
}

void buildClassifierFeatures(const float* in_norm, float* out_clf_feat, bool update_ema) {
    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        out_clf_feat[i] = in_norm[i];
    }
    const float t_n = in_norm[0];
    const float v_n = in_norm[1];
    const float a_n = in_norm[2];
    float u_clamped = in_norm[3];
    if (u_clamped < -1.0f) u_clamped = -1.0f;
    if (u_clamped >  2.0f) u_clamped =  2.0f;
    const float i_n = in_norm[4];

    out_clf_feat[5] = t_n * v_n;
    out_clf_feat[6] = (1.0f - u_clamped) * i_n;
    out_clf_feat[7] = 0.25f * (
        fabsf(t_n - 0.5f) + fabsf(v_n - 0.3f) + fabsf(a_n - 0.5f) +
        fabsf(in_norm[3] - 0.5f) + fabsf(i_n - 0.3f)
    );

    float dt = 0.0f;
    float dv = 0.0f;
    if (update_ema) {
        if (!g_ema_initialized) {
            g_ema_temp_norm   = t_n;
            g_ema_volt_norm   = in_norm[3];
            g_ema_initialized = true;
        }
        dt = t_n - g_ema_temp_norm;
        dv = in_norm[3] - g_ema_volt_norm;
        g_ema_temp_norm = (1.0f - kEmaAlphaSlow) * g_ema_temp_norm + kEmaAlphaSlow * t_n;
        g_ema_volt_norm = (1.0f - kEmaAlphaSlow) * g_ema_volt_norm + kEmaAlphaSlow * in_norm[3];
    }
    float dt_scaled = 4.0f * dt;
    float dv_scaled = 4.0f * dv;
    if (dt_scaled < -2.0f) dt_scaled = -2.0f;
    if (dt_scaled >  2.0f) dt_scaled =  2.0f;
    if (dv_scaled < -2.0f) dv_scaled = -2.0f;
    if (dv_scaled >  2.0f) dv_scaled =  2.0f;
    out_clf_feat[8] = dt_scaled;
    out_clf_feat[9] = dv_scaled;
}

void runClassifierInt8Softmax(const float* clf_feat,
                              float* out_probs,
                              FaultClassId* out_cls,
                              float* out_conf) {
    int8_t in_q[kClfInputDim];
    int8_t out_q[kClfOutputDim];
    for (int i = 0; i < kClfInputDim; ++i) {
        in_q[i] = quantizeToInt8(clf_feat[i], kClfInputScale, kClfInputZeroPoint);
    }
    aiClassifierForwardInt8(in_q, out_q);

    float logits[kClfOutputDim];
    float max_logit = -1e9f;
    for (int c = 0; c < kClfOutputDim; ++c) {
        logits[c] = dequantizeFromInt8(out_q[c], kClfOutputScale, kClfOutputZeroPoint);
        if (logits[c] > max_logit) max_logit = logits[c];
    }

    float exp_sum = 0.0f;
    int   best_c  = 0;
    for (int c = 0; c < kClfOutputDim; ++c) {
        out_probs[c] = expf(logits[c] - max_logit);
        exp_sum += out_probs[c];
    }
    const float inv_sum = (exp_sum > 0.0f) ? (1.0f / exp_sum) : 1.0f;
    for (int c = 0; c < kClfOutputDim; ++c) {
        out_probs[c] *= inv_sum;
        if (out_probs[c] > out_probs[best_c]) best_c = c;
    }
    *out_cls  = static_cast<FaultClassId>(best_c);
    *out_conf = out_probs[best_c];
}

} // namespace

// ============================================================================
// LIFECYCLE
// ============================================================================

bool aiInferenceInit() {
    if (g_model_info.initialized) {
        return true;
    }

    const bool  preserve_thr   = g_model_info.threshold_from_nvs ||
                                 (g_model_info.threshold >= AI_ANOMALY_THRESHOLD_MIN &&
                                  g_model_info.threshold <= AI_ANOMALY_THRESHOLD_MAX &&
                                  g_model_info.total_inferences > 0);
    const float prev_threshold = g_model_info.threshold;
    const bool  prev_from_nvs  = g_model_info.threshold_from_nvs;

    memset(&g_model_info, 0, sizeof(g_model_info));
    resetResultFields(g_last_result, AI_CLASS_UNKNOWN);

    g_model_info.initialized        = false;
    g_model_info.init_error         = AI_INIT_OK;
    g_model_info.unsupported_opcode = -1;
    g_model_info.model_size_bytes       = kAiModelByteSize;
    g_model_info.clf_model_size_bytes   = kClfModelByteSize;
    g_model_info.total_model_size_bytes = kAiTotalModelByteSize;
    g_model_info.inspected_op_count     = kAiLayerCount + kClfLayerCount;
    const size_t max_h = (kClfMaxHiddenDim > kAiMaxHiddenDim) ? kClfMaxHiddenDim : kAiMaxHiddenDim;
    g_model_info.arena_total_bytes  = sizeof(int8_t) * max_h * 2U;
    g_model_info.arena_used_bytes   = g_model_info.arena_total_bytes;
    g_model_info.threshold          = preserve_thr ? prev_threshold : AI_ANOMALY_THRESHOLD_DEFAULT;
    g_model_info.threshold_from_nvs = preserve_thr ? prev_from_nvs  : false;
    g_model_info.latent_threshold   = g_lat_calibrated ? g_lat_threshold : kAiLatentThreshold;
    g_model_info.latent_calibrated  = g_lat_calibrated;
    g_model_info.total_inferences   = 0;
    g_consecutive_anomalies         = 0;
    g_ema_initialized               = false;

    // 1. Validate frozen scaler constants
    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        if (!isFiniteFloat(kScalerMin[i]) ||
            !isFiniteFloat(kScalerRange[i]) ||
            kScalerRange[i] <= 0.0f) {
            g_model_info.init_error = AI_INIT_ERR_INVALID_SCALER;
            BB_LOGF("[AI] ERROR: Invalid frozen scaler constant at feature %d.\n", i);
            return false;
        }
    }

    // 2. Validate bare-metal model dimensions and quantization params
    if (kAiInputDim != AI_FEATURE_COUNT || kAiOutputDim != AI_FEATURE_COUNT) {
        g_model_info.init_error = AI_INIT_ERR_INVALID_TENSOR_SHAPE;
        BB_LOGF("[AI] ERROR: Model dims must be %d (got %d/%d).\n",
                AI_FEATURE_COUNT, kAiInputDim, kAiOutputDim);
        return false;
    }
    if (!isFiniteFloat(kAiInputScale)  || kAiInputScale  <= 0.0f ||
        !isFiniteFloat(kAiOutputScale) || kAiOutputScale <= 0.0f) {
        g_model_info.init_error = AI_INIT_ERR_INVALID_QUANT_PARAMS;
        BB_LOGLN("[AI] ERROR: Invalid model quantization scale.");
        return false;
    }

    g_model_info.input_type        = AI_TENSOR_INT8;
    g_model_info.output_type       = AI_TENSOR_INT8;
    g_model_info.input_scale       = kAiInputScale;
    g_model_info.input_zero_point  = kAiInputZeroPoint;
    g_model_info.output_scale      = kAiOutputScale;
    g_model_info.output_zero_point = kAiOutputZeroPoint;

    // 3. Initialize trend & Kalman prognostics modules
    aiTrendInit();
    aiTrendSetThreshold(g_model_info.threshold);
    aiPrognosticsInit();

    g_model_info.initialized = true;
    g_model_info.init_error  = AI_INIT_OK;

    // 4. Boot self-test: run bare-metal INT8 inference on a known normal vector
#if AI_SELF_TEST_ENABLED
    {
        const float self_test_raw[AI_FEATURE_COUNT] = { 75.0f, 0.08f, 1.00f, 13.9f, 6.5f };
        bool self_test_pass = true;
        int8_t st_in_q[AI_FEATURE_COUNT];
        int8_t st_out_q[AI_FEATURE_COUNT];
        float  norm[AI_FEATURE_COUNT];

        for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
            const float mn  = scalerGetMin(i);
            const float rng = scalerGetRange(i);
            norm[i] = (rng > 0.0f) ? ((self_test_raw[i] - mn) / rng) : 0.0f;
            if (!isFiniteFloat(norm[i])) { self_test_pass = false; break; }
            st_in_q[i] = quantizeToInt8(norm[i], kAiInputScale, kAiInputZeroPoint);
        }

        if (self_test_pass) {
            aiModelForwardInt8(st_in_q, st_out_q);
            float sq_sum = 0.0f;
            for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
                const float out_val = dequantizeFromInt8(
                    st_out_q[i], kAiOutputScale, kAiOutputZeroPoint);
                if (!isFiniteFloat(out_val)) { self_test_pass = false; break; }
                const float d = norm[i] - out_val;
                sq_sum += d * d;
            }
            if (self_test_pass) {
                const float self_test_mse = sq_sum / static_cast<float>(AI_FEATURE_COUNT);
                if (self_test_mse > AI_SELF_TEST_MSE_CEILING) {
                    BB_LOGF("[AI] WARNING: Self-test MSE=%.6f > ceiling %.6f — model may be miscalibrated.\n",
                            self_test_mse, AI_SELF_TEST_MSE_CEILING);
                } else {
                    BB_LOGF("[AI] Self-test PASSED: MSE=%.6f (< %.6f ceiling).\n",
                            self_test_mse, AI_SELF_TEST_MSE_CEILING);
                }
            }
        }
    }
#endif // AI_SELF_TEST_ENABLED

    BB_LOGF("[AI] Ready (BlackBox X-AI Dual-INT8): AE=%lu B + Clf=%lu B (%lu B total) | Ops=%u | Scratch=%u B | Thr=%.6f%s | LatD2=%.2f\n",
            static_cast<unsigned long>(g_model_info.model_size_bytes),
            static_cast<unsigned long>(g_model_info.clf_model_size_bytes),
            static_cast<unsigned long>(g_model_info.total_model_size_bytes),
            static_cast<unsigned int>(g_model_info.inspected_op_count),
            static_cast<unsigned int>(g_model_info.arena_used_bytes),
            g_model_info.threshold,
            g_model_info.threshold_from_nvs ? " (NVS)" : " (default)",
            g_model_info.latent_threshold);
    BB_LOGF("[AI] Input: INT8 (scale=%.8f, zp=%ld) | Output: INT8 (scale=%.8f, zp=%ld)\n",
            g_model_info.input_scale, static_cast<long>(g_model_info.input_zero_point),
            g_model_info.output_scale, static_cast<long>(g_model_info.output_zero_point));

    return true;
}

float aiInferenceSetThreshold(float new_threshold, bool from_nvs) {
    float clamped = new_threshold;
    if (clamped < AI_ANOMALY_THRESHOLD_MIN) clamped = AI_ANOMALY_THRESHOLD_MIN;
    if (clamped > AI_ANOMALY_THRESHOLD_MAX) clamped = AI_ANOMALY_THRESHOLD_MAX;
    g_model_info.threshold          = clamped;
    g_model_info.threshold_from_nvs = from_nvs;
    aiTrendSetThreshold(clamped);
    BB_LOGF("[AI] Threshold updated to %.6f (%s).\n", clamped, from_nvs ? "NVS" : "runtime");
    return clamped;
}

void aiInferenceSetBiasCorrection(const float* corr, bool from_nvs) {
    if (!corr) return;
    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        float v = corr[i];
        if (!isFiniteFloat(v)) v = 0.0f;
        if (v < -6.0f) v = -6.0f;
        if (v >  6.0f) v =  6.0f;
        g_bias_corr[i] = v;
    }
    g_bias_corr_active = true;
    BB_LOGF("[AI] TinyOL residual bias adaptation active (%s).\n", from_nvs ? "NVS" : "runtime");
}

void aiInferenceClearBiasCorrection() {
    memset(g_bias_corr, 0, sizeof(g_bias_corr));
    g_bias_corr_active = false;
}

const float* aiInferenceGetBiasCorrection(bool* out_active) {
    if (out_active) *out_active = g_bias_corr_active;
    return g_bias_corr;
}

void aiInferenceSetLatentManifold(const float* mean, const float* inv_var, float threshold, bool from_nvs) {
    if (!mean || !inv_var) return;
    for (int d = 0; d < AI_LATENT_DIM; ++d) {
        g_lat_mean[d]    = isFiniteFloat(mean[d]) ? mean[d] : kAiLatentMean[d];
        float iv         = (isFiniteFloat(inv_var[d]) && inv_var[d] > 0.0f) ? inv_var[d] : 1.0f;
        if (iv > 10000.0f) iv = 10000.0f;
        g_lat_inv_var[d] = iv;
    }
    g_lat_threshold = (isFiniteFloat(threshold) && threshold >= 2.0f) ? threshold : kAiLatentThreshold;
    g_lat_calibrated = true;
    g_model_info.latent_threshold  = g_lat_threshold;
    g_model_info.latent_calibrated = true;
    BB_LOGF("[AI] Welford 8D latent manifold calibrated (thr=%.2f, %s).\n",
            g_lat_threshold, from_nvs ? "NVS" : "runtime");
}

void aiInferenceClearLatentManifold() {
    memset(g_lat_mean, 0, sizeof(g_lat_mean));
    memset(g_lat_inv_var, 0, sizeof(g_lat_inv_var));
    g_lat_threshold                = kAiLatentThreshold;
    g_lat_calibrated               = false;
    g_model_info.latent_threshold  = kAiLatentThreshold;
    g_model_info.latent_calibrated = false;
}

// ============================================================================
// INFERENCE
// ============================================================================

AiInferenceResult aiInferenceRun(const SensorSnapshot& snap) {
    AiInferenceResult res;
    resetResultFields(res, AI_CLASS_ERROR);

    if (!g_model_info.initialized) {
        g_consecutive_anomalies = 0;
        g_last_result = res;
        return res;
    }

    // Guard: run on full 5-feature snapshot, or 4-feature degraded mode (without current sensor)
    const bool has_full_5   = validateSensorData(snap);
    const bool has_degraded = !has_full_5 &&
                              validateSensorDataMinimum(snap) &&
                              ((snap.valid_flags & SENSOR_FLAG_ACCEL_VALID) != 0) &&
                              isFiniteFloat(snap.accel_mag_g);
    if (!has_full_5 && !has_degraded) {
        g_consecutive_anomalies = 0;
        resetResultFields(res, AI_CLASS_SKIPPED_INVALID_SENSOR);
        g_last_result = res;
        return res;
    }

    // 5-feature extraction — order MUST match scaler and training data
    const bool has_curr = ((snap.valid_flags & SENSOR_FLAG_CURR_VALID) != 0);
    const float raw_features[AI_FEATURE_COUNT] = {
        snap.temperature_c,
        snap.vibration_g,
        snap.accel_mag_g,
        snap.voltage_v,
        has_curr ? snap.current_a : (scalerGetMin(4) + 0.5f * scalerGetRange(4))
    };

    // --- Step 1: Normalize using active scaler (calibrated or frozen) ---
    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        const float min_val   = scalerGetMin(i);
        const float range_val = scalerGetRange(i);
        const float norm_val  = (raw_features[i] - min_val) / range_val;
        if (!isFiniteFloat(norm_val)) {
            g_consecutive_anomalies = 0;
            resetResultFields(res, AI_CLASS_SKIPPED_INVALID_SENSOR);
            g_last_result = res;
            return res;
        }
        res.input_norm[i] = norm_val;
        // Track out-of-range features (intentional anomaly signal)
        if (norm_val < 0.0f || norm_val > 1.0f) {
            res.out_of_range_mask |= static_cast<uint8_t>(1U << i);
        }
    }

    // --- Step 2: Quantize input & run bare-metal INT8 inference ---
    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        res.input_int8[i] = quantizeToInt8(
            res.input_norm[i],
            g_model_info.input_scale,
            g_model_info.input_zero_point
        );
    }

    int8_t latent_q[AI_LATENT_DIM]{};
    const uint32_t start_us = micros();
    aiModelForwardInt8(res.input_int8, res.output_int8, latent_q);

    // Run 8D Latent Mahalanobis + 10-feature Supervised Fault Classifier in same inference cycle
    res.latent_distance = computeLatentMahalanobis(latent_q, res.latent_z);
    float clf_feat[kClfInputDim]{};
    buildClassifierFeatures(res.input_norm, clf_feat, true);
    runClassifierInt8Softmax(clf_feat, res.class_probs, &res.predicted_fault, &res.predicted_fault_conf);

    res.inference_time_us = static_cast<uint32_t>(micros() - start_us);
    g_model_info.total_inferences++;

    // --- Step 3: Dequantize output + apply TinyOL residual bias adaptation ---
    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        float out_val = dequantizeFromInt8(
            res.output_int8[i],
            g_model_info.output_scale,
            g_model_info.output_zero_point
        );
        if (g_bias_corr_active) {
            out_val += g_bias_corr[i];
        }
        res.output_norm[i] = out_val;
    }

    // --- Step 5: Compute per-feature squared errors, MSE, feature contributions ---
    // If current sensor is absent (4-sensor GPIO34 mode), exclude feature 4 from MSE/blame
    // so an unwired channel never triggers false positives (Masked DAE handles masked input).
    float sq_err_sum  = 0.0f;
    float max1_err    = -1.0f;
    float max2_err    = -1.0f;
    uint8_t max1_idx  = 0;
    uint8_t max2_idx  = 1;
    uint8_t active_features = 0;

    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        if (!isFiniteFloat(res.output_norm[i])) {
            g_consecutive_anomalies = 0;
            resetResultFields(res, AI_CLASS_ERROR);
            g_last_result = res;
            return res;
        }
        if (i == 4 && !has_curr) {
            res.feature_sq_err[i] = 0.0f;
            continue;
        }
        active_features++;
        const float diff = res.input_norm[i] - res.output_norm[i];
        const float sq   = diff * diff;
        res.feature_sq_err[i] = sq;
        sq_err_sum += sq;

        // Track top-2 error features
        if (sq > max1_err) {
            max2_err = max1_err; max2_idx = max1_idx;
            max1_err = sq;       max1_idx = static_cast<uint8_t>(i);
        } else if (sq > max2_err) {
            max2_err = sq; max2_idx = static_cast<uint8_t>(i);
        }
    }

    const float mse = (active_features > 0)
        ? (sq_err_sum / static_cast<float>(active_features))
        : 0.0f;
    if (!isFiniteFloat(mse)) {
        g_consecutive_anomalies = 0;
        resetResultFields(res, AI_CLASS_ERROR);
        g_last_result = res;
        return res;
    }

    // Per-feature contribution percentages
    const float denom = (sq_err_sum > 0.0f) ? sq_err_sum : 1.0f;
    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        res.feature_contribution_pct[i] = (res.feature_sq_err[i] / denom) * 100.0f;
    }

    res.mse                   = mse;
    res.threshold             = g_model_info.threshold;
    res.mse_ratio             = (g_model_info.threshold > 0.0f) ? (mse / g_model_info.threshold) : 0.0f;
    res.valid                 = true;
    res.primary_error_feature   = max1_idx;
    res.secondary_error_feature = max2_idx;

    // --- Step 6: Confidence & grade ---
    res.confidence     = aiComputeConfidence(mse, g_model_info.threshold);
    res.severity_score = aiComputeSeverityScore(mse, g_model_info.threshold);
    res.grade          = aiComputeGrade(mse, g_model_info.threshold);

    // --- Step 7: Update trend, CUSUM drift, Kalman prognostics & Hybrid Ensemble decision ---
    const bool thr_anomaly = (mse > g_model_info.threshold);
    aiTrendPush(mse, res.input_norm, thr_anomaly, millis());
    const TrendReport trend = aiTrendCompute();
    res.trend = trend.direction;

    const float active_lat_thr = g_lat_calibrated ? g_lat_threshold : kAiLatentThreshold;
    const float lat_ratio      = (active_lat_thr > 0.0f) ? (res.latent_distance / active_lat_thr) : 0.0f;
    const float clf_fault_prob = 1.0f - res.class_probs[FAULT_NORMAL];

    // If TinyOL bench calibration is active, rely on adapted AE + adapted Welford latent + CUSUM
    // (don't let the static car classifier false-alarm on custom bench voltages like 5V USB).
    const bool clf_fault_valid =
        !g_bias_corr_active &&
        (res.predicted_fault != FAULT_NORMAL) &&
        !(res.predicted_fault == FAULT_ELECTRICAL_OVERCURRENT && !has_curr);
    const bool clf_strong = clf_fault_valid && (res.predicted_fault_conf >= 0.85f);

    // Hybrid Ensemble Score: normalized fuse of AE MSE, Latent D^2, CUSUM, and Classifier prob
    res.ensemble_score =
        0.45f * res.mse_ratio +
        0.20f * lat_ratio +
        0.25f * (clf_fault_valid ? clf_fault_prob * 2.0f : 0.0f) +
        (trend.cusum_drift_detected ? 0.40f : 0.0f);

    const bool is_raw_anomaly =
        thr_anomaly ||
        (trend.cusum_drift_detected && mse > (0.55f * g_model_info.threshold)) ||
        (res.latent_distance > active_lat_thr && mse > (0.65f * g_model_info.threshold)) ||
        clf_strong;

    // Smart root-cause alignment: when the supervised classifier identifies a specific
    // fault with high confidence (>=85%) and its physical channel shows clear error,
    // use it as primary (fixes coupled faults like overcurrent vs voltage sag).
    if (is_raw_anomaly && !g_bias_corr_active && res.predicted_fault_conf >= 0.85f) {
        const uint8_t clf_primary = aiFaultClassToPrimaryFeature(res.predicted_fault);
        if (clf_primary < AI_FEATURE_COUNT &&
            (clf_primary != 4U || has_curr) &&
            res.feature_sq_err[clf_primary] > 0.02f) {
            if (clf_primary != max1_idx) {
                res.secondary_error_feature = max1_idx;
            }
            res.primary_error_feature = clf_primary;
        }
    }

    res.prognosis = aiPrognosticsUpdate(snap, mse, g_model_info.threshold, millis());

    // --- Step 8: Temporal alert state machine ---
    if (is_raw_anomaly) {
        res.classification = AI_CLASS_ANOMALY;
        res.raw_anomaly    = true;
        g_consecutive_anomalies++;
        res.consecutive_anomalies = g_consecutive_anomalies;

        if (g_consecutive_anomalies < AI_ALERT_CONSECUTIVE_COUNT) {
            res.alert_triggered = false;
            res.alert_onset     = false;
            res.alert_state     = AI_ALERT_PENDING;
        } else if (g_consecutive_anomalies == AI_ALERT_CONSECUTIVE_COUNT) {
            res.alert_triggered = true;
            res.alert_onset     = true;
            res.alert_state     = AI_ALERT_ONSET;
        } else {
            res.alert_triggered = true;
            res.alert_onset     = false;
            res.alert_state     = AI_ALERT_PERSISTENT;
        }
    } else {
        res.classification        = AI_CLASS_NORMAL;
        res.raw_anomaly           = false;
        g_consecutive_anomalies   = 0;
        res.consecutive_anomalies = 0;
        res.alert_triggered       = false;
        res.alert_onset           = false;
        res.alert_state           = AI_ALERT_NONE;
    }

    g_last_result = res;
    return res;
}

// ============================================================================
// DIAGNOSTICS
// ============================================================================

void aiInferencePrintDiagnostic(const SensorSnapshot& snap, const AiInferenceResult& res) {
    BB_LOGLN("============= AI DIAGNOSTIC TRACE =============");
    BB_LOGF("Mode: %s | Flags: 0x%02X | Class: %s | Grade: %s | Alert: %s | Trend: %s\n",
            snap.simulated_mode ? "SIM" : "HW",
            snap.valid_flags,
            aiClassificationToString(res.classification),
            aiGradeToString(res.grade),
            aiAlertStateToString(res.alert_state),
            aiTrendToString(res.trend));

    if (!res.valid) {
        BB_LOGLN("Inference skipped/invalid — no tensor trace available.");
        BB_LOGLN("===============================================");
        return;
    }

    const float raw[AI_FEATURE_COUNT] = {
        snap.temperature_c, snap.vibration_g, snap.accel_mag_g,
        snap.voltage_v, snap.current_a
    };

    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        BB_LOGF("  [%-11s] raw=%8.4f %s | norm=%7.4f%s | i8_in=%4d | i8_out=%4d | dq=%7.4f | sq_err=%8.6f | %5.1f%%\n",
                aiFeatureIndexToName(static_cast<uint8_t>(i)),
                raw[i],
                aiFeatureIndexToUnit(static_cast<uint8_t>(i)),
                res.input_norm[i],
                (res.out_of_range_mask >> i) & 1 ? "!" : " ",
                static_cast<int>(res.input_int8[i]),
                static_cast<int>(res.output_int8[i]),
                res.output_norm[i],
                res.feature_sq_err[i],
                res.feature_contribution_pct[i]);
    }

    BB_LOGF("MSE: %.6f | Thresh: %.6f | Ratio: %.2fx | Conf: %.2f | Score: %.1f/10\n",
            res.mse, res.threshold, res.mse_ratio, res.confidence, res.severity_score);
    const float p_pct = (res.primary_error_feature < AI_FEATURE_COUNT)
                            ? res.feature_contribution_pct[res.primary_error_feature] : 0.0f;
    const float s_pct = (res.secondary_error_feature < AI_FEATURE_COUNT)
                            ? res.feature_contribution_pct[res.secondary_error_feature] : 0.0f;
    BB_LOGF("Primary: %s (%.1f%%) | Secondary: %s (%.1f%%) | Inf: %lu us | Consec: %lu\n",
            aiFeatureIndexToName(res.primary_error_feature), p_pct,
            aiFeatureIndexToName(res.secondary_error_feature), s_pct,
            static_cast<unsigned long>(res.inference_time_us),
            static_cast<unsigned long>(res.consecutive_anomalies));
    BB_LOGLN("===============================================");
}

void aiInferencePrintContributions(const AiInferenceResult& res) {
    if (!res.valid) {
        BB_LOGLN("[AI] No valid inference result for contribution report.");
        return;
    }
    BB_LOGLN("[AI] Feature Contributions:");
    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        BB_LOGF("  [%d] %-11s  sq_err=%.6f  contrib=%.1f%%  %s\n",
                i,
                aiFeatureIndexToName(static_cast<uint8_t>(i)),
                res.feature_sq_err[i],
                res.feature_contribution_pct[i],
                (i == res.primary_error_feature) ? "<-- PRIMARY" :
                (i == res.secondary_error_feature) ? "<-- SECONDARY" : "");
    }
}

// ============================================================================
// ACCESSORS
// ============================================================================

const AiModelInfo& aiInferenceGetModelInfo() {
    return g_model_info;
}

const AiInferenceResult& aiInferenceGetLastResult() {
    return g_last_result;
}

// ============================================================================
// STRING HELPERS
// ============================================================================

const char* aiClassificationToString(AiClassification cls) {
    switch (cls) {
        case AI_CLASS_NORMAL:                 return "NORMAL";
        case AI_CLASS_ANOMALY:                return "ANOMALY";
        case AI_CLASS_SKIPPED_INVALID_SENSOR: return "SENSOR_ERROR";
        case AI_CLASS_ERROR:                  return "AI_ERROR";
        default:                              return "UNKNOWN";
    }
}

const char* aiAlertStateToString(AiAlertState st) {
    switch (st) {
        case AI_ALERT_NONE:       return "NONE";
        case AI_ALERT_PENDING:    return "PENDING";
        case AI_ALERT_ONSET:      return "ONSET";
        case AI_ALERT_PERSISTENT: return "PERSISTENT";
        default:                  return "UNKNOWN";
    }
}

const char* aiInitErrorToString(AiInitError err) {
    switch (err) {
        case AI_INIT_OK:                             return "OK";
        case AI_INIT_ERR_SCHEMA_MISMATCH:            return "SCHEMA_MISMATCH";
        case AI_INIT_ERR_UNSUPPORTED_OPERATOR:       return "UNSUPPORTED_OPERATOR";
        case AI_INIT_ERR_OP_REGISTER_FAILED:         return "OP_REGISTER_FAILED";
        case AI_INIT_ERR_ALLOCATE_TENSORS:           return "ALLOCATE_TENSORS_FAILED";
        case AI_INIT_ERR_INVALID_TENSOR_PTR:         return "NULL_TENSOR_PTR";
        case AI_INIT_ERR_INVALID_TENSOR_SHAPE:       return "INVALID_TENSOR_SHAPE";
        case AI_INIT_ERR_UNSUPPORTED_TENSOR_TYPE:    return "UNSUPPORTED_TENSOR_TYPE";
        case AI_INIT_ERR_PER_AXIS_QUANT_UNSUPPORTED: return "PER_AXIS_QUANT_UNSUPPORTED";
        case AI_INIT_ERR_INVALID_QUANT_PARAMS:       return "INVALID_QUANT_PARAMS";
        case AI_INIT_ERR_INVALID_SCALER:             return "INVALID_SCALER";
        default:                                     return "UNKNOWN";
    }
}

const char* aiTensorTypeToString(AiTensorDataType t) {
    switch (t) {
        case AI_TENSOR_INT8:    return "INT8";
        case AI_TENSOR_FLOAT32: return "FLOAT32";
        default:                return "OTHER";
    }
}

const char* aiFeatureIndexToName(uint8_t idx) {
    switch (idx) {
        case 0:  return "temperature";
        case 1:  return "vibration";
        case 2:  return "accel_mag";
        case 3:  return "voltage";
        case 4:  return "current";
        default: return "unknown";
    }
}

const char* aiFeatureIndexToUnit(uint8_t idx) {
    switch (idx) {
        case 0:  return "C  ";
        case 1:  return "g  ";
        case 2:  return "g  ";
        case 3:  return "V  ";
        case 4:  return "A  ";
        default: return "   ";
    }
}

const char* aiFaultClassToString(FaultClassId cls) {
    switch (cls) {
        case FAULT_NORMAL:                 return "NORMAL";
        case FAULT_ENGINE_OVERHEAT:        return "ENGINE_OVERHEAT";
        case FAULT_WHEEL_VIBRATION:        return "WHEEL_VIBRATION";
        case FAULT_BATTERY_LOW:            return "BATTERY_LOW";
        case FAULT_ELECTRICAL_OVERCURRENT: return "ELECTRICAL_OVERCURRENT";
        case FAULT_SUSPENSION_SHOCK:       return "SUSPENSION_SHOCK";
        case FAULT_MULTIPLE_SIMULTANEOUS:  return "MULTIPLE_SIMULTANEOUS";
        case FAULT_GRADUAL_THERMAL_DRIFT:  return "GRADUAL_THERMAL_DRIFT";
        default:                           return "UNKNOWN";
    }
}

uint8_t aiFaultClassToPrimaryFeature(FaultClassId cls) {
    switch (cls) {
        case FAULT_ENGINE_OVERHEAT:
        case FAULT_GRADUAL_THERMAL_DRIFT:  return 0U;
        case FAULT_WHEEL_VIBRATION:        return 1U;
        case FAULT_SUSPENSION_SHOCK:       return 2U;
        case FAULT_BATTERY_LOW:            return 3U;
        case FAULT_ELECTRICAL_OVERCURRENT: return 4U;
        default:                           return 255U;
    }
}

AiBenchmarkResult aiInferenceRunBenchmark(uint16_t iterations) {
    AiBenchmarkResult bm{};
    if (!g_model_info.initialized || iterations == 0U) return bm;
    bm.iterations        = iterations;
    bm.total_model_bytes = kAiTotalModelByteSize;
    bm.min_us            = 0xFFFFFFFFUL;
    bm.max_us            = 0U;

    const int8_t in_ae[kAiInputDim]   = { -17, -25, -3, -5, -17 };
    const float  clf_f[kClfInputDim]  = { 0.25f, 0.1f, 0.48f, 0.45f, 0.25f, 0.025f, 0.14f, 0.12f, 0.0f, 0.0f };
    int8_t out_ae[kAiOutputDim]{};
    int8_t lat_q[AI_LATENT_DIM]{};
    float  lat_z[AI_LATENT_DIM]{};
    float  probs[kClfOutputDim]{};
    FaultClassId cls = FAULT_NORMAL;
    float conf = 0.0f;

    uint64_t total_us = 0ULL;
    volatile uint32_t sink = 0U;
    for (uint16_t i = 0U; i < iterations; ++i) {
        const uint32_t t0 = micros();
        aiModelForwardInt8(in_ae, out_ae, lat_q);
        const float d2 = computeLatentMahalanobis(lat_q, lat_z);
        runClassifierInt8Softmax(clf_f, probs, &cls, &conf);
        const uint32_t dt = static_cast<uint32_t>(micros() - t0);
        total_us += dt;
        if (dt < bm.min_us) bm.min_us = dt;
        if (dt > bm.max_us) bm.max_us = dt;
        sink ^= static_cast<uint32_t>(out_ae[0]) ^ static_cast<uint32_t>(d2 > 0.0f);
    }
    (void)sink;
    bm.avg_us = static_cast<uint32_t>(total_us / iterations);
    bm.inf_per_sec = (bm.avg_us > 0U) ? (1000000.0f / static_cast<float>(bm.avg_us)) : 0.0f;
    return bm;
}
