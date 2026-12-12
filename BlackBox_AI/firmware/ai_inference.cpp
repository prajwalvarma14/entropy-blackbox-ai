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

static_assert(AI_FEATURE_COUNT == kScalerFeatureCount && AI_FEATURE_COUNT == 3,
              "Feature count mismatch between blackbox_config.h and scaler_v2.h");
static_assert(AI_ALERT_CONSECUTIVE_COUNT >= 1,
              "AI_ALERT_CONSECUTIVE_COUNT must be at least 1");

namespace {

// 16-byte aligned static tensor arena (zero dynamic allocation)
alignas(16) uint8_t g_tensor_arena[AI_TENSOR_ARENA_BYTES];

// Minimal operator resolver for inspected ops
tflite::MicroMutableOpResolver<4> g_resolver;
bool g_ops_registered = false;

const tflite::Model*      g_model       = nullptr;
tflite::MicroInterpreter* g_interpreter = nullptr;
TfLiteTensor*             g_input       = nullptr;
TfLiteTensor*             g_output      = nullptr;

AiModelInfo       g_model_info  = {};
AiInferenceResult g_last_result = {};

uint32_t g_consecutive_anomalies = 0;

inline bool isFiniteFloat(float v) {
    return !isnan(v) && !isinf(v);
}

void resetResultFields(AiInferenceResult& res, AiClassification cls) {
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
    res.timestamp_ms          = millis();
    res.primary_error_feature = 255;
}

// Validate tensor shape strictly: allow [3] or [1, 3]
bool isValidFeatureTensorShape(const TfLiteTensor* tensor) {
    if (!tensor || !tensor->dims) {
        return false;
    }
    if (tensor->dims->size == 1) {
        return tensor->dims->data[0] == AI_FEATURE_COUNT;
    }
    if (tensor->dims->size == 2) {
        return (tensor->dims->data[0] == 1) &&
               (tensor->dims->data[1] == AI_FEATURE_COUNT);
    }
    return false;
}

AiTensorDataType mapTfLiteType(TfLiteType t) {
    if (t == kTfLiteInt8) {
        return AI_TENSOR_INT8;
    }
    if (t == kTfLiteFloat32) {
        return AI_TENSOR_FLOAT32;
    }
    return AI_TENSOR_OTHER;
}

// Validate per-tensor quantization and explicitly reject per-axis quantization
AiInitError validateAndExtractQuantParams(const TfLiteTensor* tensor,
                                          AiTensorDataType dtype,
                                          float* out_scale,
                                          int32_t* out_zero_point) {
    if (!tensor || !out_scale || !out_zero_point) {
        return AI_INIT_ERR_INVALID_TENSOR_PTR;
    }

    if (dtype == AI_TENSOR_FLOAT32) {
        *out_scale = 0.0f;
        *out_zero_point = 0;
        return AI_INIT_OK;
    }

    if (dtype != AI_TENSOR_INT8) {
        return AI_INIT_ERR_UNSUPPORTED_TENSOR_TYPE;
    }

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

    // Explicitly reject per-axis / multi-channel quantization
    if (aq->scale->size != 1 || aq->zero_point->size != 1) {
        return AI_INIT_ERR_PER_AXIS_QUANT_UNSUPPORTED;
    }

    const float scale = aq->scale->data[0];
    const int32_t zp  = aq->zero_point->data[0];

    if (!isFiniteFloat(scale) || scale <= 0.0f) {
        return AI_INIT_ERR_INVALID_QUANT_PARAMS;
    }

    *out_scale      = scale;
    *out_zero_point = zp;
    return AI_INIT_OK;
}

// Inspect actual operators embedded in the flatbuffer model graph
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
        if (!code) {
            return false;
        }
        // Handle both current builtin_code and legacy deprecated_builtin_code
        const tflite::BuiltinOperator op =
            (code->builtin_code() != tflite::BuiltinOperator_ADD)
                ? code->builtin_code()
                : static_cast<tflite::BuiltinOperator>(code->deprecated_builtin_code());

        BB_LOGF("[AI] Model op[%lu]: BuiltinOperator=%d\n",
                static_cast<unsigned long>(i), static_cast<int>(op));

        const bool supported =
            (op == tflite::BuiltinOperator_QUANTIZE) ||
            (op == tflite::BuiltinOperator_FULLY_CONNECTED) ||
            (op == tflite::BuiltinOperator_RELU) ||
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
    if (q < -128) {
        q = -128;
    } else if (q > 127) {
        q = 127;
    }
    return static_cast<int8_t>(q);
}

float dequantizeFromInt8(int8_t q_val, float scale, int32_t zero_point) {
    return static_cast<float>(static_cast<int32_t>(q_val) - zero_point) * scale;
}

} // namespace

bool aiInferenceInit() {
    // Idempotent guard: safe against repeated initialization calls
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
    g_model_info.threshold          = AI_ANOMALY_THRESHOLD;

    g_consecutive_anomalies = 0;

    // 1. Validate frozen scaler ranges against division-by-zero
    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        if (!isFiniteFloat(kScalerMin[i]) ||
            !isFiniteFloat(kScalerRange[i]) ||
            kScalerRange[i] <= 0.0f) {
            g_model_info.init_error = AI_INIT_ERR_INVALID_SCALER;
            BB_LOGF("[AI] ERROR: Invalid scaler constant at index %d.\n", i);
            return false;
        }
    }

    // 2. Load flatbuffer model and check schema version
    g_model = tflite::GetModel(g_blackbox_v2_autoencoder_int8);
    if (!g_model || g_model->version() != TFLITE_SCHEMA_VERSION) {
        g_model_info.init_error = AI_INIT_ERR_SCHEMA_MISMATCH;
        BB_LOGF("[AI] ERROR: Model schema mismatch (got %lu, expected %d).\n",
                g_model ? static_cast<unsigned long>(g_model->version()) : 0UL,
                TFLITE_SCHEMA_VERSION);
        return false;
    }

    // 3. Inspect actual model graph operators before registering resolver
    if (!inspectModelOperators(g_model,
                               &g_model_info.inspected_op_count,
                               &g_model_info.unsupported_opcode)) {
        g_model_info.init_error = AI_INIT_ERR_UNSUPPORTED_OPERATOR;
        BB_LOGF("[AI] ERROR: Model requires unregistered BuiltinOperator=%ld.\n",
                static_cast<long>(g_model_info.unsupported_opcode));
        return false;
    }

    // 4. Register operators once (safe against repeated aiInferenceInit calls)
    if (!g_ops_registered) {
        if (g_resolver.AddQuantize() != kTfLiteOk ||
            g_resolver.AddFullyConnected() != kTfLiteOk ||
            g_resolver.AddRelu() != kTfLiteOk ||
            g_resolver.AddDequantize() != kTfLiteOk) {
            g_model_info.init_error = AI_INIT_ERR_OP_REGISTER_FAILED;
            BB_LOGLN("[AI] ERROR: Failed to register TFLM operators.");
            return false;
        }
        g_ops_registered = true;
    }

    // 5. Construct static MicroInterpreter once (zero heap allocation)
    static tflite::MicroInterpreter static_interpreter(
        g_model, g_resolver, g_tensor_arena, AI_TENSOR_ARENA_BYTES
    );
    g_interpreter = &static_interpreter;

    // 6. Allocate tensors in static arena
    if (g_interpreter->AllocateTensors() != kTfLiteOk) {
        g_model_info.init_error = AI_INIT_ERR_ALLOCATE_TENSORS;
        BB_LOGLN("[AI] ERROR: AllocateTensors() failed.");
        return false;
    }

    g_model_info.arena_used_bytes = g_interpreter->arena_used_bytes();

    // 7. Inspect input & output tensors
    g_input  = g_interpreter->input(0);
    g_output = g_interpreter->output(0);

    if (!g_input || !g_output) {
        g_model_info.init_error = AI_INIT_ERR_INVALID_TENSOR_PTR;
        BB_LOGLN("[AI] ERROR: Null input or output tensor.");
        return false;
    }

    if (!isValidFeatureTensorShape(g_input) || !isValidFeatureTensorShape(g_output)) {
        g_model_info.init_error = AI_INIT_ERR_INVALID_TENSOR_SHAPE;
        BB_LOGLN("[AI] ERROR: Input/output tensor shape must be [3] or [1, 3].");
        return false;
    }

    g_model_info.input_type  = mapTfLiteType(g_input->type);
    g_model_info.output_type = mapTfLiteType(g_output->type);

    // 8. Validate per-tensor quantization parameters (reject per-axis quantization)
    AiInitError q_err = validateAndExtractQuantParams(
        g_input, g_model_info.input_type,
        &g_model_info.input_scale, &g_model_info.input_zero_point
    );
    if (q_err != AI_INIT_OK) {
        g_model_info.init_error = q_err;
        BB_LOGF("[AI] ERROR: Input quantization validation failed (%s).\n",
                aiInitErrorToString(q_err));
        return false;
    }

    q_err = validateAndExtractQuantParams(
        g_output, g_model_info.output_type,
        &g_model_info.output_scale, &g_model_info.output_zero_point
    );
    if (q_err != AI_INIT_OK) {
        g_model_info.init_error = q_err;
        BB_LOGF("[AI] ERROR: Output quantization validation failed (%s).\n",
                aiInitErrorToString(q_err));
        return false;
    }

    g_model_info.initialized = true;
    g_model_info.init_error  = AI_INIT_OK;

    BB_LOGF("[AI] Model ready: %lu B | Ops: %u | Arena used: %u / %u B\n",
            static_cast<unsigned long>(g_model_info.model_size_bytes),
            static_cast<unsigned int>(g_model_info.inspected_op_count),
            static_cast<unsigned int>(g_model_info.arena_used_bytes),
            static_cast<unsigned int>(g_model_info.arena_total_bytes));
    BB_LOGF("[AI] Input: %s (scale=%.8f, zp=%ld) | Output: %s (scale=%.8f, zp=%ld)\n",
            aiTensorTypeToString(g_model_info.input_type),
            g_model_info.input_scale,
            static_cast<long>(g_model_info.input_zero_point),
            aiTensorTypeToString(g_model_info.output_type),
            g_model_info.output_scale,
            static_cast<long>(g_model_info.output_zero_point));
    BB_LOGF("[AI] Frozen threshold: %.6f\n", g_model_info.threshold);

    return true;
}

AiInferenceResult aiInferenceRun(const SensorSnapshot& snap) {
    AiInferenceResult res;
    resetResultFields(res, AI_CLASS_ERROR);

    if (!g_model_info.initialized || !g_interpreter || !g_input || !g_output) {
        g_consecutive_anomalies = 0;
        g_last_result = res;
        return res;
    }

    // Strict guard: never run inference on missing or invalid required features
    if (!validateSensorData(snap)) {
        g_consecutive_anomalies = 0;
        resetResultFields(res, AI_CLASS_SKIPPED_INVALID_SENSOR);
        g_last_result = res;
        return res;
    }

    // Frozen feature order: [temperature_c, vibration_g, voltage_v]
    const float raw_features[AI_FEATURE_COUNT] = {
        snap.temperature_c,
        snap.vibration_g,
        snap.voltage_v
    };

    // 1. Normalize into training feature space using frozen scaler_v2.h
    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        const float norm_val = (raw_features[i] - kScalerMin[i]) / kScalerRange[i];
        if (!isFiniteFloat(norm_val)) {
            g_consecutive_anomalies = 0;
            resetResultFields(res, AI_CLASS_SKIPPED_INVALID_SENSOR);
            g_last_result = res;
            return res;
        }
        res.input_norm[i] = norm_val;
    }

    // 2. Populate input tensor using inspected quantization parameters
    if (g_model_info.input_type == AI_TENSOR_INT8) {
        for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
            g_input->data.int8[i] = quantizeToInt8(
                res.input_norm[i],
                g_model_info.input_scale,
                g_model_info.input_zero_point
            );
        }
    } else {
        for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
            g_input->data.f[i] = res.input_norm[i];
        }
    }

    // 3. Execute local TFLite Micro inference with microsecond timing
    const uint32_t start_us = micros();
    const TfLiteStatus invoke_status = g_interpreter->Invoke();
    res.inference_time_us = static_cast<uint32_t>(micros() - start_us);

    if (invoke_status != kTfLiteOk) {
        g_consecutive_anomalies = 0;
        resetResultFields(res, AI_CLASS_ERROR);
        BB_LOGLN("[AI] ERROR: interpreter->Invoke() failed.");
        g_last_result = res;
        return res;
    }

    // 4. Dequantize output tensor back into normalized feature space
    if (g_model_info.output_type == AI_TENSOR_INT8) {
        for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
            res.output_norm[i] = dequantizeFromInt8(
                g_output->data.int8[i],
                g_model_info.output_scale,
                g_model_info.output_zero_point
            );
        }
    } else {
        for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
            res.output_norm[i] = g_output->data.f[i];
        }
    }

    // 5. Compute MSE strictly in normalized feature space
    float sq_err_sum = 0.0f;
    float max_sq_err = -1.0f;
    uint8_t max_idx  = 0;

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

        if (sq > max_sq_err) {
            max_sq_err = sq;
            max_idx = static_cast<uint8_t>(i);
        }
    }

    const float mse = sq_err_sum / static_cast<float>(AI_FEATURE_COUNT);
    if (!isFiniteFloat(mse)) {
        g_consecutive_anomalies = 0;
        resetResultFields(res, AI_CLASS_ERROR);
        g_last_result = res;
        return res;
    }

    res.mse                   = mse;
    res.primary_error_feature = max_idx;
    res.valid                 = true;

    // 6. Separate raw AI classification from temporal alert-triggered state
    if (mse > AI_ANOMALY_THRESHOLD) {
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

const AiModelInfo& aiInferenceGetModelInfo() {
    return g_model_info;
}

const AiInferenceResult& aiInferenceGetLastResult() {
    return g_last_result;
}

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
        case 2:  return "voltage";
        default: return "unknown";
    }
}