#ifndef AI_INFERENCE_H
#define AI_INFERENCE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "blackbox_config.h"
#include "sensor_manager.h"

enum AiInitError : uint8_t {
    AI_INIT_OK = 0,
    AI_INIT_ERR_SCHEMA_MISMATCH,
    AI_INIT_ERR_UNSUPPORTED_OPERATOR,
    AI_INIT_ERR_OP_REGISTER_FAILED,
    AI_INIT_ERR_ALLOCATE_TENSORS,
    AI_INIT_ERR_INVALID_TENSOR_PTR,
    AI_INIT_ERR_INVALID_TENSOR_SHAPE,
    AI_INIT_ERR_UNSUPPORTED_TENSOR_TYPE,
    AI_INIT_ERR_PER_AXIS_QUANT_UNSUPPORTED,
    AI_INIT_ERR_INVALID_QUANT_PARAMS,
    AI_INIT_ERR_INVALID_SCALER
};

enum AiClassification : uint8_t {
    AI_CLASS_UNKNOWN = 0,
    AI_CLASS_NORMAL,
    AI_CLASS_ANOMALY,
    AI_CLASS_SKIPPED_INVALID_SENSOR,
    AI_CLASS_ERROR
};

enum AiAlertState : uint8_t {
    AI_ALERT_NONE = 0,
    AI_ALERT_PENDING,      // Raw anomaly detected, below consecutive count
    AI_ALERT_ONSET,        // Exact cycle consecutive count was reached
    AI_ALERT_PERSISTENT    // Ongoing anomaly beyond onset cycle
};

enum AiTensorDataType : uint8_t {
    AI_TENSOR_OTHER = 0,
    AI_TENSOR_INT8,
    AI_TENSOR_FLOAT32
};

struct AiModelInfo {
    bool initialized;
    AiInitError init_error;
    int32_t unsupported_opcode; // Valid when init_error == AI_INIT_ERR_UNSUPPORTED_OPERATOR
    uint8_t inspected_op_count;

    uint32_t model_size_bytes;
    size_t arena_total_bytes;
    size_t arena_used_bytes;

    AiTensorDataType input_type;
    AiTensorDataType output_type;
    float input_scale;
    int32_t input_zero_point;
    float output_scale;
    int32_t output_zero_point;
    float threshold;
};

struct AiInferenceResult {
    AiClassification classification;
    AiAlertState alert_state;

    bool valid;            // True only when inference completed with finite MSE
    bool raw_anomaly;      // True when valid && mse > AI_ANOMALY_THRESHOLD
    bool alert_triggered;  // True when raw_anomaly && consecutive >= AI_ALERT_CONSECUTIVE_COUNT
    bool alert_onset;      // True ONLY on the transition cycle into alert_triggered

    // Normalized input & reconstructed output [temperature_c, vibration_g, voltage_v]
    float input_norm[AI_FEATURE_COUNT];
    float output_norm[AI_FEATURE_COUNT];
    float feature_sq_err[AI_FEATURE_COUNT];

    float mse;
    float threshold;
    uint32_t inference_time_us;
    uint32_t consecutive_anomalies;
    uint32_t timestamp_ms;
    uint8_t primary_error_feature; // 0=temp, 1=vib, 2=volt, 255=none
};

// Lifecycle (safe to call repeatedly; idempotent once initialized)
bool aiInferenceInit();

// Execute inference strictly on validated sensor snapshot
AiInferenceResult aiInferenceRun(const SensorSnapshot& snap);

// Read-only accessors
const AiModelInfo& aiInferenceGetModelInfo();
const AiInferenceResult& aiInferenceGetLastResult();

// String formatters
const char* aiClassificationToString(AiClassification cls);
const char* aiAlertStateToString(AiAlertState st);
const char* aiInitErrorToString(AiInitError err);
const char* aiTensorTypeToString(AiTensorDataType t);
const char* aiFeatureIndexToName(uint8_t idx);

#endif // AI_INFERENCE_H