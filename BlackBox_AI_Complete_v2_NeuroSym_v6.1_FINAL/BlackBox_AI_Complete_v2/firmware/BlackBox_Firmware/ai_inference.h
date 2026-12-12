#ifndef AI_INFERENCE_H
#define AI_INFERENCE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "blackbox_config.h"
#include "sensor_manager.h"
#include "ai_confidence.h"
#include "ai_trend.h"
#include "ai_prognostics.h"

constexpr int AI_LATENT_DIM        = 8;
constexpr int AI_FAULT_CLASS_COUNT = 8;

// ============================================================================
// AI INFERENCE ENGINE — BlackBox X-AI Dual-Model Bare-Metal Engine
//
// Features: [temperature_c, vibration_g, accel_mag_g, voltage_v, current_a]
// Models:
//   1. Masked Denoising Autoencoder (5->24->8->24->5 INT8) + 8D Latent Manifold
//   2. Supervised Spatio-Temporal Fault Classifier (10->32->20->8 INT8)
//   3. CUSUM Sequential Drift + 2-State Kalman Prognostics (RUL / TTF)
//   4. TinyOL Residual Bias + Welford Online Latent Manifold Learning
// ============================================================================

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
    AI_ALERT_NONE      = 0,
    AI_ALERT_PENDING,       // Raw anomaly detected, below consecutive count
    AI_ALERT_ONSET,         // Exact cycle consecutive count was reached
    AI_ALERT_PERSISTENT     // Ongoing anomaly beyond onset cycle
};

enum AiTensorDataType : uint8_t {
    AI_TENSOR_OTHER   = 0,
    AI_TENSOR_INT8,
    AI_TENSOR_FLOAT32
};

enum FaultClassId : uint8_t {
    FAULT_NORMAL                = 0,
    FAULT_ENGINE_OVERHEAT       = 1,
    FAULT_WHEEL_VIBRATION       = 2,
    FAULT_BATTERY_LOW           = 3,
    FAULT_ELECTRICAL_OVERCURRENT = 4,
    FAULT_SUSPENSION_SHOCK      = 5,
    FAULT_MULTIPLE_SIMULTANEOUS = 6,
    FAULT_GRADUAL_THERMAL_DRIFT = 7
};

struct AiBenchmarkResult {
    uint16_t iterations;
    uint32_t avg_us;
    uint32_t min_us;
    uint32_t max_us;
    float    inf_per_sec;
    uint32_t total_model_bytes;
};

struct AiModelInfo {
    bool           initialized;
    AiInitError    init_error;
    int32_t        unsupported_opcode;
    uint8_t        inspected_op_count;

    uint32_t       model_size_bytes;
    uint32_t       clf_model_size_bytes;
    uint32_t       total_model_size_bytes;
    size_t         arena_total_bytes;
    size_t         arena_used_bytes;

    AiTensorDataType input_type;
    AiTensorDataType output_type;
    float            input_scale;
    int32_t          input_zero_point;
    float            output_scale;
    int32_t          output_zero_point;

    float            threshold;           // Active MSE threshold (NVS or default)
    bool             threshold_from_nvs;  // True if threshold was loaded from NVS
    float            latent_threshold;    // Active Mahalanobis latent threshold
    bool             latent_calibrated;   // True if Welford latent stats calibrated
    uint32_t         total_inferences;    // Lifetime inference counter
};

struct AiInferenceResult {
    AiClassification  classification;
    AiAlertState      alert_state;
    AnomalyGrade      grade;             // NEW: severity grade
    TrendDirection    trend;             // NEW: current MSE trend direction

    bool     valid;
    bool     raw_anomaly;
    bool     alert_triggered;
    bool     alert_onset;

    // 5-feature normalized input & reconstructed output
    float    input_norm[AI_FEATURE_COUNT];
    float    output_norm[AI_FEATURE_COUNT];
    float    feature_sq_err[AI_FEATURE_COUNT];
    float    feature_contribution_pct[AI_FEATURE_COUNT]; // NEW: % of total MSE per feature

    // INT8 quantized tensor values for diagnostics
    int8_t   input_int8[AI_FEATURE_COUNT];
    int8_t   output_int8[AI_FEATURE_COUNT];

    float    mse;
    float    threshold;
    float    confidence;         // NEW: [0.0–1.0] certainty of classification
    float    severity_score;     // NEW: [0.0–10.0] human-readable severity index
    float    mse_ratio;          // NEW: mse / threshold ratio

    uint32_t inference_time_us;
    uint32_t consecutive_anomalies;
    uint32_t timestamp_ms;

    uint8_t  primary_error_feature;    // 0=temp,1=vib,2=accel,3=volt,4=curr, 255=none
    uint8_t  secondary_error_feature;  // NEW: second-highest error feature
    uint8_t  out_of_range_mask;        // NEW: bitmask of features outside [0,1]

    // BlackBox X-AI Multi-Model Fields
    float           latent_z[AI_LATENT_DIM];           // 8D bottleneck latent vector
    float           latent_distance;                   // Normalized diagonal Mahalanobis D^2
    float           class_probs[AI_FAULT_CLASS_COUNT]; // 8-class Softmax probabilities
    FaultClassId    predicted_fault;                   // Argmax fault class
    float           predicted_fault_conf;              // Probability of predicted class
    float           ensemble_score;                    // Hybrid multi-engine anomaly score
    PrognosisReport prognosis;                         // Kalman velocities & Time-To-Fault
};

// ============================================================================
// LIFECYCLE
// ============================================================================

// Initialize AI engine. Safe to call repeatedly (idempotent once initialized).
// Returns false with detailed error code in AiModelInfo if any step fails.
bool aiInferenceInit();

// Update the active threshold at runtime (from NVS or calibration result).
// Clamps to [AI_ANOMALY_THRESHOLD_MIN, AI_ANOMALY_THRESHOLD_MAX].
// Returns the clamped value that was actually applied.
float aiInferenceSetThreshold(float new_threshold, bool from_nvs);

// TinyOL on-device residual bias adaptation (centers reconstruction on local hardware baseline)
void aiInferenceSetBiasCorrection(const float* corr, bool from_nvs);
void aiInferenceClearBiasCorrection();
const float* aiInferenceGetBiasCorrection(bool* out_active);

// Online Welford Latent Manifold calibration (centers 8D Mahalanobis metric on local hardware)
void aiInferenceSetLatentManifold(const float* mean, const float* inv_var, float threshold, bool from_nvs);
void aiInferenceClearLatentManifold();

// Execute inference strictly on a validated sensor snapshot.
AiInferenceResult aiInferenceRun(const SensorSnapshot& snap);

// Microsecond on-chip stress benchmark of the full multi-engine AI stack
AiBenchmarkResult aiInferenceRunBenchmark(uint16_t iterations = 200U);

// ============================================================================
// DIAGNOSTICS
// ============================================================================

// Print full diagnostic trace (raw -> norm -> int8 -> dequant -> sq_err -> MSE -> grade)
void aiInferencePrintDiagnostic(const SensorSnapshot& snap, const AiInferenceResult& res);

// Print per-feature contribution report
void aiInferencePrintContributions(const AiInferenceResult& res);

// ============================================================================
// READ-ONLY ACCESSORS
// ============================================================================

const AiModelInfo&       aiInferenceGetModelInfo();
const AiInferenceResult& aiInferenceGetLastResult();

// ============================================================================
// STRING HELPERS
// ============================================================================

const char* aiClassificationToString(AiClassification cls);
const char* aiAlertStateToString(AiAlertState st);
const char* aiInitErrorToString(AiInitError err);
const char* aiTensorTypeToString(AiTensorDataType t);
const char* aiFeatureIndexToName(uint8_t idx);
const char* aiFeatureIndexToUnit(uint8_t idx);
const char* aiFaultClassToString(FaultClassId cls);
uint8_t     aiFaultClassToPrimaryFeature(FaultClassId cls);

#endif // AI_INFERENCE_H
