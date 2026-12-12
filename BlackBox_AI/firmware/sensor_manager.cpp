#include "sensor_manager.h"

#include <Arduino.h>
#include <Wire.h>
#include <math.h>

#if !BLACKBOX_SIMULATED_SENSORS
  #if ENABLE_MAX6675
    #include <max6675.h>
  #endif
  #if ENABLE_MPU6050
    #include <Adafruit_MPU6050.h>
    #include <Adafruit_Sensor.h>
  #endif
  #if ENABLE_INA219
    #include <Adafruit_INA219.h>
  #endif
#endif

namespace {

constexpr float kGravityMps2 = 9.80665f;

SensorSnapshot g_snap = {};

// Non-blocking per-sensor schedule timestamps
uint32_t g_last_mpu_ms   = 0;
uint32_t g_last_max_ms   = 0;
uint32_t g_last_ina_ms   = 0;

// Static circular window for MPU6050 vibration RMS calculation
float    g_mag_window[VIBRATION_WINDOW_SIZE] = {0.0f};
uint8_t  g_mag_index = 0;
uint8_t  g_mag_count = 0;

// Simulation state
SimProfile g_sim_profile  = SIM_PROFILE_NORMAL;
float      g_drift_factor = 0.0f;   // For GRADUAL_DRIFT profile (0.0 → 1.0 over time)

#if !BLACKBOX_SIMULATED_SENSORS
  #if ENABLE_MAX6675
    MAX6675 g_thermocouple(PIN_MAX6675_SCK, PIN_MAX6675_CS, PIN_MAX6675_SO);
  #endif
  #if ENABLE_MPU6050
    Adafruit_MPU6050 g_mpu;
  #endif
  #if ENABLE_INA219
    Adafruit_INA219 g_ina219(INA219_I2C_ADDR);
  #endif
#endif

inline bool isFiniteFloat(float v) {
    return !isnan(v) && !isinf(v);
}

inline void setFlag(uint8_t& mask, uint8_t flag, bool state) {
    if (state) {
        mask |= flag;
    } else {
        mask &= static_cast<uint8_t>(~flag);
    }
}

void pushAccelMagSample(float mag_g) {
    g_mag_window[g_mag_index] = mag_g;
    g_mag_index = static_cast<uint8_t>((g_mag_index + 1U) % VIBRATION_WINDOW_SIZE);
    if (g_mag_count < VIBRATION_WINDOW_SIZE) {
        g_mag_count++;
    }
}

float computeWindowRmsG() {
    if (g_mag_count == 0) {
        return NAN;
    }
    float sum = 0.0f;
    for (uint8_t i = 0; i < g_mag_count; ++i) {
        sum += g_mag_window[i];
    }
    const float mean = sum / static_cast<float>(g_mag_count);

    float sq_sum = 0.0f;
    for (uint8_t i = 0; i < g_mag_count; ++i) {
        const float diff = g_mag_window[i] - mean;
        sq_sum += diff * diff;
    }
    return sqrtf(sq_sum / static_cast<float>(g_mag_count));
}

} // namespace

void sensorManagerInit() {
    g_snap = {};
    g_snap.temperature_c = NAN;
    g_snap.vibration_g   = NAN;
    g_snap.accel_mag_g   = NAN;
    g_snap.voltage_v     = NAN;
    g_snap.current_a     = NAN;
    g_snap.valid_flags   = 0;
    g_snap.temp_err      = SENSOR_ERR_NOT_INITIALIZED;
    g_snap.vib_err       = SENSOR_ERR_NOT_INITIALIZED;
    g_snap.volt_err      = SENSOR_ERR_NOT_INITIALIZED;
    g_snap.curr_err      = SENSOR_ERR_NOT_INITIALIZED;
    g_snap.sample_seq    = 0;
    g_snap.last_update_ms = millis();
    g_snap.simulated_mode = (BLACKBOX_SIMULATED_SENSORS != 0);

    g_mag_index = 0;
    g_mag_count = 0;

#if BLACKBOX_SIMULATED_SENSORS
    g_snap.max6675_ready = true;
    g_snap.mpu6050_ready = true;
    g_snap.ina219_ready  = true;
    BB_LOGLN("[SENSOR] Running in SIMULATED sensor mode (BLACKBOX_SIMULATED_SENSORS=1).");
#else
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(400000);

  #if ENABLE_MAX6675
    // MAX6675 has no begin(); verify initial read after power-up
    g_snap.max6675_ready = true;
    BB_LOGLN("[SENSOR] MAX6675 configured on software SPI.");
  #else
    g_snap.max6675_ready = false;
    g_snap.temp_err = SENSOR_ERR_DISABLED;
  #endif

  #if ENABLE_MPU6050
    if (g_mpu.begin(MPU6050_I2C_ADDR, &Wire)) {
        g_mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
        g_mpu.setGyroRange(MPU6050_RANGE_500_DEG);
        g_mpu.setFilterBandwidth(MPU6050_BAND_44_HZ);
        g_snap.mpu6050_ready = true;
        BB_LOGLN("[SENSOR] MPU6050 initialized (8G, 44Hz DLPF).");
    } else {
        g_snap.mpu6050_ready = false;
        g_snap.vib_err = SENSOR_ERR_DISCONNECTED;
        BB_LOGLN("[SENSOR] ERROR: MPU6050 not detected on I2C.");
    }
  #else
    g_snap.mpu6050_ready = false;
    g_snap.vib_err = SENSOR_ERR_DISABLED;
  #endif

  #if ENABLE_INA219
    if (g_ina219.begin(&Wire)) {
        g_ina219.setCalibration_32V_2A();
        g_snap.ina219_ready = true;
        BB_LOGLN("[SENSOR] INA219 initialized (32V/2A calibration).");
    } else {
        g_snap.ina219_ready = false;
        g_snap.volt_err = SENSOR_ERR_DISCONNECTED;
        g_snap.curr_err = SENSOR_ERR_DISCONNECTED;
        BB_LOGLN("[SENSOR] ERROR: INA219 not detected on I2C.");
    }
  #else
    g_snap.ina219_ready = false;
    g_snap.volt_err = SENSOR_ERR_DISABLED;
    g_snap.curr_err = SENSOR_ERR_DISABLED;
  #endif
#endif

    const uint32_t now = millis();
    g_last_mpu_ms = now;
    g_last_max_ms = now;
    g_last_ina_ms = now;
}

bool readTemperature(float* out_temp_c, SensorErrorCode* out_err) {
    if (!out_temp_c || !out_err) {
        return false;
    }

#if BLACKBOX_SIMULATED_SENSORS
    const float t_sec = static_cast<float>(millis()) * 0.001f;
    if (g_sim_profile == SIM_PROFILE_SENSOR_FAULT_TEMP) {
        *out_temp_c = NAN;
        *out_err = SENSOR_ERR_DISCONNECTED;
        return false;
    }
    // Update drift factor (ramps from 0 → 1 over ~60 s when in GRADUAL_DRIFT)
    if (g_sim_profile == SIM_PROFILE_GRADUAL_DRIFT) {
        g_drift_factor += 0.0004f;  // ≈ 60 s to reach 1.0 at 500ms inference cycle
        if (g_drift_factor > 1.0f) g_drift_factor = 1.0f;
    } else {
        g_drift_factor = 0.0f;
    }

    if (g_sim_profile == SIM_PROFILE_ANOMALY_THERMAL_VIB || g_sim_profile == SIM_PROFILE_SIM_OVERHEAT) {
        // 12V car engine: elevated temp 105-115°C (overheat zone)
        *out_temp_c = 107.0f + 4.0f * sinf(t_sec * 0.7f);
    } else if (g_sim_profile == SIM_PROFILE_ANOMALY_ALL_FEATURES) {
        *out_temp_c = 112.0f + 2.0f * sinf(t_sec * 0.5f);
    } else if (g_sim_profile == SIM_PROFILE_GRADUAL_DRIFT) {
        // Drift from normal (75°C) → anomaly (115°C)
        *out_temp_c = 75.0f + g_drift_factor * 40.0f + 0.6f * sinf(t_sec * 0.25f);
    } else {
        // Normal operating engine temp: 70–90°C (warm running car engine)
        *out_temp_c = 78.0f + 7.0f * sinf(t_sec * 0.15f) + 1.0f * sinf(t_sec * 0.6f);
    }
    *out_err = SENSOR_OK;
    return true;
#else
  #if !ENABLE_MAX6675
    *out_temp_c = NAN;
    *out_err = SENSOR_ERR_DISABLED;
    return false;
  #else
    if (!g_snap.max6675_ready) {
        *out_temp_c = NAN;
        *out_err = SENSOR_ERR_NOT_INITIALIZED;
        return false;
    }
    const float temp = g_thermocouple.readCelsius();
    // MAX6675 library returns NAN when open-thermocouple bit (D2) is set
    if (!isFiniteFloat(temp)) {
        *out_temp_c = NAN;
        *out_err = SENSOR_ERR_DISCONNECTED;
        return false;
    }
    if (temp < LIMIT_TEMP_MIN_C || temp > LIMIT_TEMP_MAX_C) {
        *out_temp_c = NAN;
        *out_err = SENSOR_ERR_OUT_OF_RANGE;
        return false;
    }
    *out_temp_c = temp;
    *out_err = SENSOR_OK;
    return true;
  #endif
#endif
}

bool readVibration(float* out_vib_g, float* out_accel_mag_g, SensorErrorCode* out_err) {
    if (!out_vib_g || !out_accel_mag_g || !out_err) {
        return false;
    }

#if BLACKBOX_SIMULATED_SENSORS
    const float t_sec = static_cast<float>(millis()) * 0.001f;
    float sim_vib  = 0.08f + 0.02f * sinf(t_sec * 1.3f);   // Normal car idle: ~0.08g RMS
    float sim_accel = 1.0f + sim_vib;

    if (g_sim_profile == SIM_PROFILE_ANOMALY_THERMAL_VIB) {
        // Severe wheel/engine vibration: 0.5–0.7g RMS
        sim_vib  = 0.58f + 0.08f * sinf(t_sec * 6.0f);
        sim_accel = 1.0f + sim_vib;
    } else if (g_sim_profile == SIM_PROFILE_SENSOR_FAULT_VIB) {
        *out_vib_g = NAN; *out_accel_mag_g = NAN;
        *out_err = SENSOR_ERR_DISCONNECTED;
        return false;
    } else if (g_sim_profile == SIM_PROFILE_ANOMALY_ALL_FEATURES) {
        sim_vib  = 0.72f + 0.05f * sinf(t_sec * 8.0f);
        sim_accel = 1.0f + sim_vib;
    } else if (g_sim_profile == SIM_PROFILE_GRADUAL_DRIFT) {
        // Drift: idle vibration → elevated
        sim_vib  = 0.08f + g_drift_factor * 0.60f + 0.02f * sinf(t_sec * 1.3f);
        sim_accel = 1.0f + sim_vib;
    }
    *out_vib_g    = sim_vib;
    *out_accel_mag_g = sim_accel;
    *out_err = SENSOR_OK;
    return true;
#else
  #if !ENABLE_MPU6050
    *out_vib_g = NAN;
    *out_accel_mag_g = NAN;
    *out_err = SENSOR_ERR_DISABLED;
    return false;
  #else
    if (!g_snap.mpu6050_ready) {
        *out_vib_g = NAN;
        *out_accel_mag_g = NAN;
        *out_err = SENSOR_ERR_NOT_INITIALIZED;
        return false;
    }

    sensors_event_t accel, gyro, temp;
    if (!g_mpu.getEvent(&accel, &gyro, &temp)) {
        *out_vib_g = NAN;
        *out_accel_mag_g = NAN;
        *out_err = SENSOR_ERR_DISCONNECTED;
        return false;
    }

    const float ax = accel.acceleration.x / kGravityMps2;
    const float ay = accel.acceleration.y / kGravityMps2;
    const float az = accel.acceleration.z / kGravityMps2;

    if (!isFiniteFloat(ax) || !isFiniteFloat(ay) || !isFiniteFloat(az)) {
        *out_vib_g = NAN;
        *out_accel_mag_g = NAN;
        *out_err = SENSOR_ERR_NAN_OR_INF;
        return false;
    }

    // All-zero raw reading typically indicates a frozen or detached I2C bus
    if (ax == 0.0f && ay == 0.0f && az == 0.0f) {
        *out_vib_g = NAN;
        *out_accel_mag_g = NAN;
        *out_err = SENSOR_ERR_DISCONNECTED;
        return false;
    }

    const float mag_g = sqrtf(ax * ax + ay * ay + az * az);
    pushAccelMagSample(mag_g);
    *out_accel_mag_g = mag_g;

  #if BLACKBOX_VIBRATION_MODE == VIBRATION_MODE_RMS_MAG
    if (g_mag_count < (VIBRATION_WINDOW_SIZE / 2)) {
        *out_vib_g = NAN;
        *out_err = SENSOR_ERR_WARMING_UP;
        return false;
    }
    const float vib_g = computeWindowRmsG();
  #else
    const float vib_g = fabsf(mag_g - 1.0f);
  #endif

    if (!isFiniteFloat(vib_g)) {
        *out_vib_g = NAN;
        *out_err = SENSOR_ERR_NAN_OR_INF;
        return false;
    }
    if (vib_g < LIMIT_VIBRATION_MIN_G || vib_g > LIMIT_VIBRATION_MAX_G) {
        *out_vib_g = NAN;
        *out_err = SENSOR_ERR_OUT_OF_RANGE;
        return false;
    }

    *out_vib_g = vib_g;
    *out_err = SENSOR_OK;
    return true;
  #endif
#endif
}

bool readVoltage(float* out_voltage_v, SensorErrorCode* out_err) {
    if (!out_voltage_v || !out_err) {
        return false;
    }

#if BLACKBOX_SIMULATED_SENSORS
    const float t_sec = static_cast<float>(millis()) * 0.001f;
    if (g_sim_profile == SIM_PROFILE_ANOMALY_ELECTRICAL ||
        g_sim_profile == SIM_PROFILE_SIM_BATTERY_LOW    ||
        g_sim_profile == SIM_PROFILE_ANOMALY_ALL_FEATURES) {
        // Battery low / failing: 10.2–11.0V (below normal 12V range)
        *out_voltage_v = 10.4f + 0.3f * sinf(t_sec * 0.5f);
    } else if (g_sim_profile == SIM_PROFILE_ANOMALY_THERMAL_VIB) {
        // Normal charging voltage during thermal event
        *out_voltage_v = 13.5f + 0.1f * sinf(t_sec * 0.3f);
    } else if (g_sim_profile == SIM_PROFILE_GRADUAL_DRIFT) {
        // Gradually dropping voltage
        *out_voltage_v = 13.8f - g_drift_factor * 3.5f + 0.05f * sinf(t_sec * 0.2f);
    } else {
        // Normal car 12V: alternator charging 13.5–14.4V
        *out_voltage_v = 13.9f + 0.3f * sinf(t_sec * 0.15f) + 0.05f * sinf(t_sec * 0.8f);
    }
    *out_err = SENSOR_OK;
    return true;
#else
  #if !ENABLE_INA219
    *out_voltage_v = NAN;
    *out_err = SENSOR_ERR_DISABLED;
    return false;
  #else
    if (!g_snap.ina219_ready) {
        *out_voltage_v = NAN;
        *out_err = SENSOR_ERR_NOT_INITIALIZED;
        return false;
    }

    // Battery/supply voltage supplied to TinyML = bus voltage + shunt voltage
    const float bus_v   = g_ina219.getBusVoltage_V();
    const float shunt_v = g_ina219.getShuntVoltage_mV() * 0.001f;
    const float load_v  = bus_v + shunt_v;

    if (!isFiniteFloat(load_v)) {
        *out_voltage_v = NAN;
        *out_err = SENSOR_ERR_NAN_OR_INF;
        return false;
    }
    if (load_v < LIMIT_VOLTAGE_MIN_V || load_v > LIMIT_VOLTAGE_MAX_V) {
        *out_voltage_v = NAN;
        *out_err = SENSOR_ERR_OUT_OF_RANGE;
        return false;
    }

    *out_voltage_v = load_v;
    *out_err = SENSOR_OK;
    return true;
  #endif
#endif
}

bool readCurrent(float* out_current_a, SensorErrorCode* out_err) {
    if (!out_current_a || !out_err) {
        return false;
    }

#if BLACKBOX_SIMULATED_SENSORS
    const float t_sec = static_cast<float>(millis()) * 0.001f;
    if (g_sim_profile == SIM_PROFILE_ANOMALY_ELECTRICAL ||
        g_sim_profile == SIM_PROFILE_SIM_OVERCURRENT    ||
        g_sim_profile == SIM_PROFILE_ANOMALY_ALL_FEATURES) {
        // Overcurrent / short circuit: 22–26A
        *out_current_a = 23.5f + 1.5f * sinf(t_sec * 1.5f);
    } else if (g_sim_profile == SIM_PROFILE_ANOMALY_THERMAL_VIB) {
        // Elevated current from fans + extra load during thermal event: 12–16A
        *out_current_a = 13.8f + 1.2f * sinf(t_sec * 1.1f);
    } else if (g_sim_profile == SIM_PROFILE_GRADUAL_DRIFT) {
        // Gradually increasing current draw
        *out_current_a = 5.0f + g_drift_factor * 18.0f + 0.3f * sinf(t_sec * 0.4f);
    } else {
        // Normal car quiescent + accessories: 5–9A
        *out_current_a = 6.5f + 1.2f * sinf(t_sec * 0.3f) + 0.3f * sinf(t_sec * 1.1f);
    }
    *out_err = SENSOR_OK;
    return true;
#else
  #if !ENABLE_INA219
    *out_current_a = NAN;
    *out_err = SENSOR_ERR_DISABLED;
    return false;
  #else
    if (!g_snap.ina219_ready) {
        *out_current_a = NAN;
        *out_err = SENSOR_ERR_NOT_INITIALIZED;
        return false;
    }

    const float current_a = g_ina219.getCurrent_mA() * 0.001f;
    if (!isFiniteFloat(current_a)) {
        *out_current_a = NAN;
        *out_err = SENSOR_ERR_NAN_OR_INF;
        return false;
    }
    if (current_a < LIMIT_CURRENT_MIN_A || current_a > LIMIT_CURRENT_MAX_A) {
        *out_current_a = NAN;
        *out_err = SENSOR_ERR_OUT_OF_RANGE;
        return false;
    }

    *out_current_a = current_a;
    *out_err = SENSOR_OK;
    return true;
  #endif
#endif
}

bool validateSensorData(const SensorSnapshot& snap) {
    if ((snap.valid_flags & SENSOR_FLAG_MODEL_READY) != SENSOR_FLAG_MODEL_READY) {
        return false;
    }
    return isFiniteFloat(snap.temperature_c) &&
           isFiniteFloat(snap.vibration_g) &&
           isFiniteFloat(snap.voltage_v);
}

void sensorManagerUpdate(uint32_t now_ms) {
    bool updated_any = false;

    // 1. MPU6050 vibration (50 Hz)
    if (static_cast<uint32_t>(now_ms - g_last_mpu_ms) >= INTERVAL_MPU6050_MS) {
        g_last_mpu_ms = now_ms;
        float vib_g = NAN;
        float mag_g = NAN;
        SensorErrorCode err = SENSOR_OK;
        const bool ok = readVibration(&vib_g, &mag_g, &err);
        g_snap.vib_err = err;
        setFlag(g_snap.valid_flags, SENSOR_FLAG_VIB_VALID, ok);
        if (ok) {
            g_snap.vibration_g = vib_g;
            g_snap.accel_mag_g = mag_g;
        }
        updated_any = true;
    }

    // 2. MAX6675 temperature (4 Hz, respects 220 ms conversion time)
    if (static_cast<uint32_t>(now_ms - g_last_max_ms) >= INTERVAL_MAX6675_MS) {
        g_last_max_ms = now_ms;
        float temp_c = NAN;
        SensorErrorCode err = SENSOR_OK;
        const bool ok = readTemperature(&temp_c, &err);
        g_snap.temp_err = err;
        setFlag(g_snap.valid_flags, SENSOR_FLAG_TEMP_VALID, ok);
        if (ok) {
            g_snap.temperature_c = temp_c;
        }
        updated_any = true;
    }

    // 3. INA219 voltage & current (5 Hz, read independently)
    if (static_cast<uint32_t>(now_ms - g_last_ina_ms) >= INTERVAL_INA219_MS) {
        g_last_ina_ms = now_ms;

        float volt_v = NAN;
        SensorErrorCode v_err = SENSOR_OK;
        const bool v_ok = readVoltage(&volt_v, &v_err);
        g_snap.volt_err = v_err;
        setFlag(g_snap.valid_flags, SENSOR_FLAG_VOLT_VALID, v_ok);
        if (v_ok) {
            g_snap.voltage_v = volt_v;
        }

        float curr_a = NAN;
        SensorErrorCode c_err = SENSOR_OK;
        const bool c_ok = readCurrent(&curr_a, &c_err);
        g_snap.curr_err = c_err;
        setFlag(g_snap.valid_flags, SENSOR_FLAG_CURR_VALID, c_ok);
        if (c_ok) {
            g_snap.current_a = curr_a;
        }
        updated_any = true;
    }

    if (updated_any) {
        g_snap.sample_seq++;
        g_snap.last_update_ms = now_ms;
    }
}

const SensorSnapshot& sensorManagerGetSnapshot() {
    return g_snap;
}

const char* sensorErrorToString(SensorErrorCode err) {
    switch (err) {
        case SENSOR_OK:                  return "OK";
        case SENSOR_ERR_DISABLED:        return "DISABLED";
        case SENSOR_ERR_NOT_INITIALIZED: return "NOT_INIT";
        case SENSOR_ERR_DISCONNECTED:    return "DISCONNECTED";
        case SENSOR_ERR_NAN_OR_INF:      return "NAN_OR_INF";
        case SENSOR_ERR_OUT_OF_RANGE:    return "OUT_OF_RANGE";
        case SENSOR_ERR_WARMING_UP:      return "WARMING_UP";
        default:                         return "UNKNOWN";
    }
}

void sensorManagerSetSimProfile(SimProfile profile) {
    g_sim_profile = profile;
}

SimProfile sensorManagerGetSimProfile() {
    return g_sim_profile;
}