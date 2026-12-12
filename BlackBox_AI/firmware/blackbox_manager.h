#ifndef BLACKBOX_MANAGER_H
#define BLACKBOX_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "blackbox_config.h"
#include "sensor_manager.h"
#include "ai_inference.h"

enum BlackBoxEventType : uint8_t {
    EVENT_NONE = 0,
    EVENT_BOOT,
    EVENT_AI_ANOMALY,
    EVENT_AI_RECOVERY,
    EVENT_SENSOR_FAULT,
    EVENT_SENSOR_RECOVERY
};

enum SystemOperatingStatus : uint8_t {
    SYS_STATUS_BOOTING = 0,
    SYS_STATUS_NORMAL,
    SYS_STATUS_ANOMALY_PENDING, // Raw anomaly detected; awaiting consecutive confirmation
    SYS_STATUS_ANOMALY,         // Confirmed anomaly alert active
    SYS_STATUS_SENSOR_FAULT,
    SYS_STATUS_AI_FAULT
};

struct BlackBoxEvent {
    uint32_t seq_id;
    BlackBoxEventType type;
    uint32_t uptime_ms;

    float temperature_c;
    float vibration_g;
    float voltage_v;
    float current_a;
    float mse;

    AiClassification ai_class;
    uint8_t sensor_valid_flags;
    uint8_t primary_error_feature; // 0=temp, 1=vib, 2=volt, 255=none
};

struct BlackBoxState {
    SystemOperatingStatus operating_status;
    float frozen_threshold;

    SensorSnapshot latest_sensors;
    AiInferenceResult latest_ai;

    bool alert_active;
    uint32_t active_anomaly_frames;
    float active_anomaly_peak_mse;

    bool has_last_anomaly;
    BlackBoxEvent last_anomaly;

    bool has_last_sensor_fault;
    BlackBoxEvent last_sensor_fault;

    uint32_t total_anomaly_count;       // Distinct confirmed anomaly episodes
    uint32_t total_anomaly_frames;      // Total inference frames classified ANOMALY
    uint32_t total_sensor_fault_count;  // Distinct sensor fault episodes
    uint32_t total_inference_count;     // Total valid inferences completed
    uint32_t last_event_uptime_ms;
    uint32_t boot_time_ms;

    // Explicit storage honesty: events live in volatile SRAM circular buffer
    bool persistent_storage_enabled;
};

// Lifecycle
void blackboxInit();

// Update state from latest sensor snapshot and AI inference output.
// Returns true ONLY on confirmed anomaly onset to trigger immediate BLE alert.
bool blackboxProcessCycle(const SensorSnapshot& snap, const AiInferenceResult& ai_res);

// Record an event directly into the fixed circular buffer
void blackboxRecordEvent(BlackBoxEventType type,
                         const SensorSnapshot& snap,
                         const AiInferenceResult& ai_res);

// Read-only state and circular-buffer queries
const BlackBoxState& blackboxGetState();
uint8_t blackboxGetEventCount();
uint8_t blackboxGetEventCapacity();

// reverse_idx = 0 returns the most recent event, 1 returns the second most recent, etc.
bool blackboxGetRecentEvent(uint8_t reverse_idx, BlackBoxEvent* out_event);
bool blackboxGetLastAnomaly(BlackBoxEvent* out_event);
bool blackboxGetLastSensorFault(BlackBoxEvent* out_event);

uint32_t blackboxGetUptimeMs();
void blackboxFormatUptime(uint32_t uptime_ms, char* out_buf, size_t out_buf_len);

const char* blackboxEventTypeToString(BlackBoxEventType type);
const char* blackboxSystemStatusToString(SystemOperatingStatus status);

#endif // BLACKBOX_MANAGER_H