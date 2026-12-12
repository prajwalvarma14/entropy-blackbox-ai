#ifndef BLACKBOX_MANAGER_H
#define BLACKBOX_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "blackbox_config.h"
#include "sensor_manager.h"
#include "ai_inference.h"

// ============================================================================
// EVENT TYPES & SEVERITY
// ============================================================================
enum BlackBoxEventType : uint8_t {
    EVENT_NONE             = 0,
    EVENT_BOOT,
    EVENT_AI_ANOMALY,
    EVENT_AI_RECOVERY,
    EVENT_SENSOR_FAULT,
    EVENT_SENSOR_RECOVERY,
    EVENT_AI_FAULT,
    EVENT_CALIBRATION_START,   // NEW
    EVENT_CALIBRATION_DONE,    // NEW
    EVENT_THRESHOLD_UPDATED,   // NEW
    EVENT_TREND_RISING,        // NEW: rising MSE trend detected
    EVENT_DEGRADED_MODE        // NEW: running in degraded (3-feature) mode
};

enum EventSeverity : uint8_t {
    SEVERITY_INFO     = 0,
    SEVERITY_WARNING,
    SEVERITY_CRITICAL
};

enum SystemOperatingStatus : uint8_t {
    SYS_STATUS_BOOTING          = 0,
    SYS_STATUS_CALIBRATING,          // NEW: boot-time calibration in progress
    SYS_STATUS_NORMAL,
    SYS_STATUS_ANOMALY_PENDING,      // Raw anomaly, awaiting consecutive confirmation
    SYS_STATUS_ANOMALY,              // Confirmed anomaly alert active
    SYS_STATUS_ANOMALY_RISING,       // NEW: Anomaly with rising trend
    SYS_STATUS_SENSOR_FAULT,
    SYS_STATUS_AI_FAULT,
    SYS_STATUS_DEGRADED              // NEW: Running on fewer than 5 features
};

// ============================================================================
// EVENT RECORD
// ============================================================================
struct BlackBoxEvent {
    uint32_t seq_id;
    BlackBoxEventType  type;
    EventSeverity      severity;
    uint32_t           uptime_ms;

    float    temperature_c;
    float    vibration_g;
    float    accel_mag_g;         // NEW
    float    voltage_v;
    float    current_a;
    float    power_w;             // NEW
    float    mse;
    float    mse_ratio;           // NEW: mse / threshold
    float    severity_score;      // NEW: 0.0–10.0

    AiClassification  ai_class;
    AnomalyGrade      grade;      // NEW
    TrendDirection    trend;      // NEW
    uint8_t           sensor_valid_flags;
    uint8_t           primary_error_feature;
    uint8_t           secondary_error_feature;  // NEW
    uint8_t           out_of_range_mask;         // NEW
};

// ============================================================================
// SYSTEM STATE
// ============================================================================
struct BlackBoxState {
    SystemOperatingStatus  operating_status;
    float                  frozen_threshold;        // Active threshold
    bool                   threshold_from_nvs;      // NEW

    SensorSnapshot     latest_sensors;
    AiInferenceResult  latest_ai;

    bool     alert_active;
    uint32_t active_anomaly_frames;
    float    active_anomaly_peak_mse;
    float    active_anomaly_peak_severity;   // NEW: peak severity score
    AnomalyGrade active_anomaly_peak_grade;  // NEW: highest grade seen in episode

    bool         has_last_anomaly;
    BlackBoxEvent last_anomaly;

    bool         has_last_sensor_fault;
    BlackBoxEvent last_sensor_fault;

    uint32_t total_anomaly_count;
    uint32_t total_anomaly_frames;
    uint32_t total_sensor_fault_count;
    uint32_t total_ai_fault_count;
    uint32_t total_inference_count;
    uint32_t overflow_overwrite_count;
    uint32_t trend_alert_count;          // NEW: how many rising-trend events recorded
    uint32_t last_event_uptime_ms;
    uint32_t boot_time_ms;
    uint32_t boot_count_nvs;             // NEW: persistent boot counter from NVS

    bool     persistent_storage_enabled; // True when NVS is accessible
    bool     calibration_active;         // NEW: calibration mode in progress
    uint16_t calibration_sample_count;   // NEW: samples collected so far
    float    calibration_mse_sum;        // NEW: running sum for threshold calc
    float    calibration_mse_max;        // NEW: max MSE seen during calibration
    float    calibration_mse_values[CALIBRATION_MAX_SAMPLES]; // rolling sample buffer
};

// ============================================================================
// LIFECYCLE
// ============================================================================
void blackboxInit();

// Update state from latest sensor snapshot and AI inference output.
// Returns true ONLY on confirmed anomaly onset to trigger immediate BLE alert.
bool blackboxProcessCycle(const SensorSnapshot& snap, const AiInferenceResult& ai_res);

// Record an event into the fixed circular buffer
void blackboxRecordEvent(BlackBoxEventType type,
                         const SensorSnapshot& snap,
                         const AiInferenceResult& ai_res);

// ============================================================================
// CALIBRATION
// ============================================================================
// Start calibration mode — collects MSE samples on confirmed-normal inference
bool blackboxStartCalibration();

// Feed one calibration sample (call per inference during SYS_STATUS_CALIBRATING)
// Returns true when enough samples are collected and threshold is updated
bool blackboxFeedCalibrationSample(float mse);

// Abort calibration without applying result
void blackboxAbortCalibration();

// Get the last computed calibration result threshold (before NVS write)
float blackboxGetCalibrationResult();

// ============================================================================
// NVS PERSISTENCE
// ============================================================================
bool blackboxNvsLoadThreshold(float* out_threshold);
bool blackboxNvsSaveThreshold(float threshold);
bool blackboxNvsLoadBiasCorrection(float* out_corr);
bool blackboxNvsSaveBiasCorrection(const float* corr);
bool blackboxNvsLoadLatentStats(float* out_mean, float* out_inv_var, float* out_thr);
bool blackboxNvsSaveLatentStats(const float* mean, const float* inv_var, float thr);
bool blackboxNvsLoadBootCount(uint32_t* out_count);
bool blackboxNvsIncrementBootCount();

// ============================================================================
// QUERIES
// ============================================================================
const BlackBoxState& blackboxGetState();
uint8_t  blackboxGetEventCount();
uint8_t  blackboxGetEventCapacity();

bool blackboxGetRecentEvent(uint8_t reverse_idx, BlackBoxEvent* out_event);
bool blackboxGetLastAnomaly(BlackBoxEvent* out_event);
bool blackboxGetLastSensorFault(BlackBoxEvent* out_event);

uint32_t blackboxGetUptimeMs();
void     blackboxFormatUptime(uint32_t uptime_ms, char* out_buf, size_t out_buf_len);

// ============================================================================
// STRING HELPERS
// ============================================================================
const char* blackboxEventTypeToString(BlackBoxEventType type);
const char* blackboxSeverityToString(EventSeverity sev);
const char* blackboxSystemStatusToString(SystemOperatingStatus status);

#endif // BLACKBOX_MANAGER_H
