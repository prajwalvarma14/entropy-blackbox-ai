#ifndef SENSOR_MANAGER_H
#define SENSOR_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "blackbox_config.h"

// ============================================================================
// SENSOR VALIDITY FLAGS (bitmask stored in SensorSnapshot and BlackBoxEvent)
// ============================================================================
constexpr uint8_t SENSOR_FLAG_TEMP_VALID    = (1U << 0);  // MAX6675 temperature OK
constexpr uint8_t SENSOR_FLAG_VIB_VALID     = (1U << 1);  // MPU6050 vibration RMS OK
constexpr uint8_t SENSOR_FLAG_VOLT_VALID    = (1U << 2);  // INA219 voltage OK
constexpr uint8_t SENSOR_FLAG_CURR_VALID    = (1U << 3);  // INA219 current OK
constexpr uint8_t SENSOR_FLAG_ACCEL_VALID   = (1U << 4);  // MPU6050 accel magnitude OK

// All 5 features required for AI inference
constexpr uint8_t SENSOR_FLAG_MODEL_READY   = (SENSOR_FLAG_TEMP_VALID  |
                                               SENSOR_FLAG_VIB_VALID    |
                                               SENSOR_FLAG_VOLT_VALID   |
                                               SENSOR_FLAG_CURR_VALID   |
                                               SENSOR_FLAG_ACCEL_VALID);

// Minimum set required (current is optional in degraded mode)
constexpr uint8_t SENSOR_FLAG_MIN_REQUIRED  = (SENSOR_FLAG_TEMP_VALID  |
                                               SENSOR_FLAG_VIB_VALID    |
                                               SENSOR_FLAG_VOLT_VALID);

// ============================================================================
// SENSOR ERROR CODES
// ============================================================================
enum SensorErrorCode : uint8_t {
    SENSOR_OK = 0,
    SENSOR_ERR_DISABLED,
    SENSOR_ERR_NOT_INITIALIZED,
    SENSOR_ERR_DISCONNECTED,
    SENSOR_ERR_NAN_OR_INF,
    SENSOR_ERR_OUT_OF_RANGE,
    SENSOR_ERR_WARMING_UP,
    SENSOR_ERR_I2C_TIMEOUT,       // NEW: I2C bus timeout
    SENSOR_ERR_CRC_FAIL           // NEW: data integrity check failure
};

// ============================================================================
// SIMULATION PROFILES
// ============================================================================
enum SimProfile : uint8_t {
    SIM_PROFILE_NORMAL             = 0,
    SIM_PROFILE_ANOMALY_THERMAL_VIB,     // Engine overheat + wheel vibration
    SIM_PROFILE_ANOMALY_ELECTRICAL,      // Battery low + current spike
    SIM_PROFILE_ANOMALY_ALL_FEATURES,    // All features out of normal range
    SIM_PROFILE_SENSOR_FAULT_TEMP,       // Temperature sensor disconnected
    SIM_PROFILE_SENSOR_FAULT_VIB,        // Vibration sensor disconnected
    SIM_PROFILE_GRADUAL_DRIFT,           // Slow drift toward anomaly (trend test)
    SIM_PROFILE_SIM_OVERHEAT,            // Engine critical overheat only (temp > 110C)
    SIM_PROFILE_SIM_BATTERY_LOW,         // Dead/low 12V battery (voltage < 11.5V)
    SIM_PROFILE_SIM_OVERCURRENT          // Electrical overcurrent / short (current > 22A)
};

// ============================================================================
// SENSOR SNAPSHOT
// ============================================================================
struct SensorSnapshot {
    // --- Primary sensor readings ---
    float temperature_c;    // MAX6675: thermocouple temperature
    float vibration_g;      // MPU6050: rolling RMS vibration magnitude (g)
    float accel_mag_g;      // MPU6050: instantaneous acceleration magnitude (g)
    float voltage_v;        // INA219: bus voltage
    float current_a;        // INA219: shunt current

    // --- Derived / computed ---
    float power_w;          // NEW: computed power = voltage_v * current_a
    float temp_rate_c_s;    // NEW: temperature rate of change (°C per second)
    float volt_rate_v_s;    // NEW: voltage rate of change (V per second)

    // --- Validity bitmask ---
    uint8_t valid_flags;    // SENSOR_FLAG_* bitmask

    // --- Per-sensor error state ---
    SensorErrorCode temp_err;
    SensorErrorCode vib_err;
    SensorErrorCode volt_err;
    SensorErrorCode curr_err;
    SensorErrorCode accel_err;  // NEW: separate accel error code

    // --- Hardware ready flags ---
    bool max6675_ready;
    bool mpu6050_ready;
    bool ina219_ready;

    // --- Freshness tracking ---
    uint32_t sample_seq;        // Monotonic counter; AI skips repeated seq
    uint32_t last_update_ms;    // Timestamp of last full update

    bool simulated_mode;
};

// ============================================================================
// LIFECYCLE
// ============================================================================
void sensorManagerInit();
void sensorManagerUpdate(uint32_t now_ms);

// ============================================================================
// INDIVIDUAL SENSOR ACQUISITION
// ============================================================================
bool readTemperature(float* out_temp_c, SensorErrorCode* out_err);
bool readVibration(float* out_vib_g, float* out_accel_mag_g, SensorErrorCode* out_err);
bool readVoltage(float* out_voltage_v, SensorErrorCode* out_err);
bool readCurrent(float* out_current_a, SensorErrorCode* out_err);

// ============================================================================
// VALIDATION
// ============================================================================
// Returns true when all 5 AI features are valid (full model mode)
bool validateSensorData(const SensorSnapshot& snap);

// Returns true when minimum 3 features (temp, vib, volt) are valid (degraded mode)
bool validateSensorDataMinimum(const SensorSnapshot& snap);

// Returns count of valid features out of AI_FEATURE_COUNT
uint8_t countValidFeatures(const SensorSnapshot& snap);

// ============================================================================
// READ-ONLY ACCESSORS
// ============================================================================
const SensorSnapshot& sensorManagerGetSnapshot();
const char* sensorErrorToString(SensorErrorCode err);

// ============================================================================
// SIMULATION CONTROL
// ============================================================================
void sensorManagerSetSimProfile(SimProfile profile);
SimProfile sensorManagerGetSimProfile();

#endif // SENSOR_MANAGER_H
