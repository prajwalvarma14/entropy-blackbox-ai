#include "ai_inference.h"

#include <Arduino.h>
#include <math.h>
#include <string.h>

#include <Chirale_TensorFlowLite.h>
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/schema/schema_generated.h"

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
static_assert(AI_ALERT_CONSECUTIVE_COUNT >= 1,
              "AI_ALERT_CONSECUTIVE_COUNT must be at least 1");

namespace {

// 16-byte aligned static tensor arena (zero dynamic allocation)
alignas(16) uint8_t g_tensor_arena[AI_TENSOR_ARENA_BYTES];

// Operator resolver — 4 ops for quantized fully-connected autoencoder
tflite::MicroMutableOpResolver<4> g_resolver;
bool g_ops_registered = false;
bool g_interpreter_constructed = false;  // Guard against double-construction

const tflite::Model*      g_model       = nullptr;
tflite::MicroInterpreter* g_interpreter = nullptr;
TfLiteTensor*             g_input       = nullptr;
TfLiteTensor*             g_output      = nullptr;

AiModelInfo       g_model_info  = {};
AiInferenceResult g_last_result = {};
uint32_t          g_consecutive_anomalies = 0;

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
}

// Accept [N] or [1, N] tensor shapes where N == AI_FEATURE_COUNT
bool isValidFeatureTensorShape(const TfLiteTensor* tensor) {
    if (!tensor || !tensor->dims) return false;
    if (tensor->dims->size == 1)  return tensor->dims->data[0] == AI_FEATURE_COUNT;
    if (tensor->dims->size == 2)  return (tensor->dims->data[0] == 1) && (tensor->dims->data[1] == AI_FEATURE_COUNT);
    return false;
}

AiTensorDataType mapTfLiteType(TfLiteType t) {
    if (t == kTfLiteInt8)    return AI_TENSOR_INT8;
    if (t == kTfLiteFloat32) return AI_TENSOR_FLOAT32;
    return AI_TENSOR_OTHER;
}

AiInitError validateAndExtractQuantParams(const TfLiteTensor* tensor,
                                           AiTensorDataType dtype,
                                           float* out_scale,
                                           int32_t* out_zero_point) {
    if (!tensor || !out_scale || !out_zero_point) return AI_INIT_ERR_INVALID_TENSOR_PTR;

    if (dtype == AI_TENSOR_FLOAT32) {
        *out_scale = 0.0f; *out_zero_point = 0;
        return AI_INIT_OK;
    }
    if (dtype != AI_TENSOR_INT8) return AI_INIT_ERR_UNSUPPORTED_TENSOR_TYPE;

    if (tensor->quantization.type != kTfLiteAffineQuantization ||
        tensor->quantization.params == nullptr) {
        return AI_INIT_ERR_INVALID_QUANT_PARAMS;
    }

    const TfLiteAffineQuantization* aq =
        static_cast<const TfLiteAffineQuantization*>(tensor->quantization.params);

    if (!aq->scale || !aq->zero_point ||
        aq->scale->size <= 0 || aq->zero_point->size <= 0) {
        return AI_INIT_ERR_INVALID_QUANT_PARAMS;
    }
    // Reject per-axis (channel-wise) quantization
    if (aq->scale->size != 1 || aq->zero_point->size != 1) {
        return AI_INIT_ERR_PER_AXIS_QUANT_UNSUPPORTED;
    }

    const float scale = aq->scale->data[0];
    const int32_t zp  = aq->zero_point->data[0];

    if (!isFiniteFloat(scale) || scale <= 0.0f) return AI_INIT_ERR_INVALID_QUANT_PARAMS;

    *out_scale = scale; *out_zero_point = zp;
    return AI_INIT_OK;
}

// Inspect operators in the flatbuffer model graph
// FIXED: check builtin_code() == 0 (the deprecated/custom placeholder) instead of != ADD
bool inspectModelOperators(const tflite::Model* model,
                            uint8_t* out_op_count,
                            int32_t* out_unsupported_opcode) {
    if (!model || !model->operator_codes() || !out_op_count || !out_unsupported_opcode) {
        return false;
    }
    *out_op_count = 0;
    *out_unsupported_opcode = -1;

    const auto* opcodes = model->operator_codes();
    const uint32_t count = opcodes->size();
    *out_op_count = (count > 255U) ? 255U : static_cast<uint8_t>(count);

    for (uint32_t i = 0; i < count; ++i) {
        const tflite::OperatorCode* code = opcodes->Get(i);
        if (!code) return false;

        // Use deprecated_builtin_code when builtin_code() == 0 (the legacy field)
        const tflite::BuiltinOperator op =
            (code->builtin_code() == static_cast<tflite::BuiltinOperator>(0))
                ? static_cast<tflite::BuiltinOperator>(code->deprecated_builtin_code())
                : code->builtin_code();

        BB_LOGF("[AI] Model op[%lu]: BuiltinOperator=%d\n",
                static_cast<unsigned long>(i), static_cast<int>(op));

        const bool supported =
            (op == tflite::BuiltinOperator_QUANTIZE)         ||
            (op == tflite::BuiltinOperator_FULLY_CONNECTED)  ||
            (op == tflite::BuiltinOperator_RELU)             ||
            (op == tflite::BuiltinOperator_DEQUANTIZE);

        if (!supported) {
            *out_unsupported_opcode = static_cast<int32_t>(op);
            return false;
        }
    }
    return true;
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

} // namespace

// ============================================================================
// LIFECYCLE
// ============================================================================

bool aiInferenceInit() {
    if (g_model_info.initialized && g_interpreter != nullptr) {
        return true;
    }

    memset(&g_model_info, 0, sizeof(g_model_info));
    resetResultFields(g_last_result, AI_CLASS_UNKNOWN);

    g_model_info.initialized        = false;
    g_model_info.init_error         = AI_INIT_OK;
    g_model_info.unsupported_opcode = -1;
    g_model_info.model_size_bytes   = g_blackbox_v2_autoencoder_int8_len;
    g_model_info.arena_total_bytes  = AI_TENSOR_ARENA_BYTES;
    g_model_info.arena_used_bytes   = 0;
    g_model_info.threshold          = AI_ANOMALY_THRESHOLD_DEFAULT;
    g_model_info.threshold_from_nvs = false;
    g_model_info.total_inferences   = 0;
    g_consecutive_anomalies         = 0;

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

    // 2. Load flatbuffer model and verify schema version
    g_model = tflite::GetModel(g_blackbox_v2_autoencoder_int8);
    if (!g_model || g_model->version() != TFLITE_SCHEMA_VERSION) {
        g_model_info.init_error = AI_INIT_ERR_SCHEMA_MISMATCH;
        BB_LOGF("[AI] ERROR: Model schema mismatch (got %lu, expected %d).\n",
                g_model ? static_cast<unsigned long>(g_model->version()) : 0UL,
                TFLITE_SCHEMA_VERSION);
        return false;
    }

    // 3. Inspect model graph operators
    if (!inspectModelOperators(g_model,
                               &g_model_info.inspected_op_count,
                               &g_model_info.unsupported_opcode)) {
        g_model_info.init_error = AI_INIT_ERR_UNSUPPORTED_OPERATOR;
        BB_LOGF("[AI] ERROR: Unsupported BuiltinOperator=%ld in model graph.\n",
                static_cast<long>(g_model_info.unsupported_opcode));
        return false;
    }

    // 4. Register operators (once per power cycle)
    if (!g_ops_registered) {
        if (g_resolver.AddQuantize()         != kTfLiteOk ||
            g_resolver.AddFullyConnected()   != kTfLiteOk ||
            g_resolver.AddRelu()             != kTfLiteOk ||
            g_resolver.AddDequantize()       != kTfLiteOk) {
            g_model_info.init_error = AI_INIT_ERR_OP_REGISTER_FAILED;
            BB_LOGLN("[AI] ERROR: Failed to register TFLM operators.");
            return false;
        }
        g_ops_registered = true;
    }

    // 5. Construct static MicroInterpreter (guard against double-construction)
    if (!g_interpreter_constructed) {
        static tflite::MicroInterpreter static_interpreter(
            g_model, g_resolver, g_tensor_arena, AI_TENSOR_ARENA_BYTES
        );
        g_interpreter = &static_interpreter;
        g_interpreter_constructed = true;
    }

    // 6. Allocate tensors
    if (g_interpreter->AllocateTensors() != kTfLiteOk) {
        g_model_info.init_error = AI_INIT_ERR_ALLOCATE_TENSORS;
        BB_LOGLN("[AI] ERROR: AllocateTensors() failed — increase AI_TENSOR_ARENA_BYTES.");
        return false;
    }
    g_model_info.arena_used_bytes = g_interpreter->arena_used_bytes();

    // 7. Inspect & validate input/output tensors
    g_input  = g_interpreter->input(0);
    g_output = g_interpreter->output(0);

    if (!g_input || !g_output) {
        g_model_info.init_error = AI_INIT_ERR_INVALID_TENSOR_PTR;
        BB_LOGLN("[AI] ERROR: Null input or output tensor after AllocateTensors.");
        return false;
    }

    if (!isValidFeatureTensorShape(g_input) || !isValidFeatureTensorShape(g_output)) {
        g_model_info.init_error = AI_INIT_ERR_INVALID_TENSOR_SHAPE;
        BB_LOGF("[AI] ERROR: Tensor shape must be [%d] or [1, %d].\n",
                AI_FEATURE_COUNT, AI_FEATURE_COUNT);
        return false;
    }

    g_model_info.input_type  = mapTfLiteType(g_input->type);
    g_model_info.output_type = mapTfLiteType(g_output->type);

    // 8. Validate quantization parameters
    AiInitError q_err = validateAndExtractQuantParams(
        g_input, g_model_info.input_type,
        &g_model_info.input_scale, &g_model_info.input_zero_point
    );
    if (q_err != AI_INIT_OK) {
        g_model_info.init_error = q_err;
        BB_LOGF("[AI] ERROR: Input quantization failed (%s).\n", aiInitErrorToString(q_err));
        return false;
    }

    q_err = validateAndExtractQuantParams(
        g_output, g_model_info.output_type,
        &g_model_info.output_scale, &g_model_info.output_zero_point
    );
    if (q_err != AI_INIT_OK) {
        g_model_info.init_error = q_err;
        BB_LOGF("[AI] ERROR: Output quantization failed (%s).\n", aiInitErrorToString(q_err));
        return false;
    }

    // 9. Initialize trend detection module
    aiTrendInit();

    g_model_info.initialized = true;
    g_model_info.init_error  = AI_INIT_OK;

    // 10. Boot self-test: run inference on a known normal vector
#if AI_SELF_TEST_ENABLED
    {
        // Known normal input: [75°C, 0.08g, 1.00g, 13.9V, 6.5A]
        // Normalize using active scaler then run inference
        const float self_test_raw[AI_FEATURE_COUNT] = { 75.0f, 0.08f, 1.00f, 13.9f, 6.5f };
        bool self_test_pass = true;
        float self_test_mse = 0.0f;

        // Normalize
        float norm[AI_FEATURE_COUNT];
        for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
            const float mn  = scalerGetMin(i);
            const float rng = scalerGetRange(i);
            norm[i] = (rng > 0.0f) ? ((self_test_raw[i] - mn) / rng) : 0.0f;
            if (!isFiniteFloat(norm[i])) { self_test_pass = false; break; }
        }

        if (self_test_pass) {
            // Fill input tensor
            if (g_model_info.input_type == AI_TENSOR_INT8) {
                for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
                    g_input->data.int8[i] = quantizeToInt8(
                        norm[i], g_model_info.input_scale, g_model_info.input_zero_point);
                }
            } else {
                for (int i = 0; i < AI_FEATURE_COUNT; ++i) { g_input->data.f[i] = norm[i]; }
            }

            if (g_interpreter->Invoke() == kTfLiteOk) {
                float sq_sum = 0.0f;
                for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
                    float out_val;
                    if (g_model_info.output_type == AI_TENSOR_INT8) {
                        out_val = dequantizeFromInt8(g_output->data.int8[i],
                            g_model_info.output_scale, g_model_info.output_zero_point);
                    } else {
                        out_val = g_output->data.f[i];
                    }
                    if (!isFiniteFloat(out_val)) { self_test_pass = false; break; }
                    const float d = norm[i] - out_val;
                    sq_sum += d * d;
                }
                if (self_test_pass) {
                    self_test_mse = sq_sum / static_cast<float>(AI_FEATURE_COUNT);
                    if (self_test_mse > AI_SELF_TEST_MSE_CEILING) {
                        BB_LOGF("[AI] WARNING: Self-test MSE=%.6f > ceiling %.6f — model may be miscalibrated.\n",
                                self_test_mse, AI_SELF_TEST_MSE_CEILING);
                    } else {
                        BB_LOGF("[AI] Self-test PASSED: MSE=%.6f (< %.6f ceiling).\n",
                                self_test_mse, AI_SELF_TEST_MSE_CEILING);
                    }
                }
            } else {
                BB_LOGLN("[AI] WARNING: Self-test Invoke() failed.");
            }
        }
    }
#endif // AI_SELF_TEST_ENABLED

    BB_LOGF("[AI] Ready: %lu B | Ops: %u | Arena: %u/%u B | Features: %d | Threshold: %.6f%s\n",
            static_cast<unsigned long>(g_model_info.model_size_bytes),
            static_cast<unsigned int>(g_model_info.inspected_op_count),
            static_cast<unsigned int>(g_model_info.arena_used_bytes),
            static_cast<unsigned int>(g_model_info.arena_total_bytes),
            AI_FEATURE_COUNT,
            g_model_info.threshold,
            g_model_info.threshold_from_nvs ? " (NVS)" : " (default)");
    BB_LOGF("[AI] Input: %s (scale=%.8f, zp=%ld) | Output: %s (scale=%.8f, zp=%ld)\n",
            aiTensorTypeToString(g_model_info.input_type), g_model_info.input_scale,
            static_cast<long>(g_model_info.input_zero_point),
            aiTensorTypeToString(g_model_info.output_type), g_model_info.output_scale,
            static_cast<long>(g_model_info.output_zero_point));

    return true;
}

float aiInferenceSetThreshold(float new_threshold, bool from_nvs) {
    float clamped = new_threshold;
    if (clamped < AI_ANOMALY_THRESHOLD_MIN) clamped = AI_ANOMALY_THRESHOLD_MIN;
    if (clamped > AI_ANOMALY_THRESHOLD_MAX) clamped = AI_ANOMALY_THRESHOLD_MAX;
    g_model_info.threshold          = clamped;
    g_model_info.threshold_from_nvs = from_nvs;
    BB_LOGF("[AI] Threshold updated to %.6f (%s).\n", clamped, from_nvs ? "NVS" : "runtime");
    return clamped;
}

// ============================================================================
// INFERENCE
// ============================================================================

AiInferenceResult aiInferenceRun(const SensorSnapshot& snap) {
    AiInferenceResult res;
    resetResultFields(res, AI_CLASS_ERROR);

    if (!g_model_info.initialized || !g_interpreter || !g_input || !g_output) {
        g_consecutive_anomalies = 0;
        g_last_result = res;
        return res;
    }

    // Guard: never run inference on invalid sensor data
    if (!validateSensorData(snap)) {
        g_consecutive_anomalies = 0;
        resetResultFields(res, AI_CLASS_SKIPPED_INVALID_SENSOR);
        aiTrendPush(0.0f, nullptr, false, millis());
        g_last_result = res;
        return res;
    }

    // 5-feature extraction — order MUST match scaler and training data
    const float raw_features[AI_FEATURE_COUNT] = {
        snap.temperature_c,
        snap.vibration_g,
        snap.accel_mag_g,
        snap.voltage_v,
        snap.current_a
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

    // --- Step 2: Fill input tensor ---
    if (g_model_info.input_type == AI_TENSOR_INT8) {
        for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
            const int8_t q = quantizeToInt8(
                res.input_norm[i],
                g_model_info.input_scale,
                g_model_info.input_zero_point
            );
            res.input_int8[i]        = q;
            g_input->data.int8[i]    = q;
        }
    } else {
        for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
            g_input->data.f[i] = res.input_norm[i];
        }
    }

    // --- Step 3: Run inference ---
    const uint32_t start_us   = micros();
    const TfLiteStatus status = g_interpreter->Invoke();
    res.inference_time_us     = static_cast<uint32_t>(micros() - start_us);

    if (status != kTfLiteOk) {
        g_consecutive_anomalies = 0;
        resetResultFields(res, AI_CLASS_ERROR);
        BB_LOGLN("[AI] ERROR: interpreter->Invoke() failed.");
        g_last_result = res;
        return res;
    }

    g_model_info.total_inferences++;

    // --- Step 4: Dequantize output tensor ---
    if (g_model_info.output_type == AI_TENSOR_INT8) {
        for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
            const int8_t q_out   = g_output->data.int8[i];
            res.output_int8[i]   = q_out;
            res.output_norm[i]   = dequantizeFromInt8(
                q_out,
                g_model_info.output_scale,
                g_model_info.output_zero_point
            );
        }
    } else {
        for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
            res.output_norm[i] = g_output->data.f[i];
        }
    }

    // --- Step 5: Compute per-feature squared errors, MSE, feature contributions ---
    float sq_err_sum  = 0.0f;
    float max1_err    = -1.0f;
    float max2_err    = -1.0f;
    uint8_t max1_idx  = 0;
    uint8_t max2_idx  = 1;

    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        if (!isFiniteFloat(res.output_norm[i])) {
            g_consecutive_anomalies = 0;
            resetResultFields(res, AI_CLASS_ERROR);
            g_last_result = res;
            return res;
        }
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

    const float mse = sq_err_sum / static_cast<float>(AI_FEATURE_COUNT);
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

    // --- Step 7: Update trend window ---
    const bool is_raw_anomaly = (mse > g_model_info.threshold);
    aiTrendPush(mse, res.input_norm, is_raw_anomaly, millis());
    const TrendReport& trend = aiTrendGetLastReport();
    res.trend = trend.direction;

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
    BB_LOGF("Primary: %s (%.1f%%) | Secondary: %s (%.1f%%) | Inf: %lu us | Consec: %lu\n",
            aiFeatureIndexToName(res.primary_error_feature),
            res.feature_contribution_pct[res.primary_error_feature],
            aiFeatureIndexToName(res.secondary_error_feature),
            res.feature_contribution_pct[res.secondary_error_feature],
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
