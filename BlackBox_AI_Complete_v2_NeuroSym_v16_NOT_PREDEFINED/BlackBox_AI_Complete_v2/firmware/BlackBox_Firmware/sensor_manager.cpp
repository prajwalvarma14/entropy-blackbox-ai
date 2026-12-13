#include "sensor_manager.h"

#include <Arduino.h>
#include <Wire.h>
#include <math.h>

#if !BLACKBOX_SIMULATED_SENSORS
  #if ENABLE_MAX6675
    #include <max6675.h>
  #endif
#endif

namespace {

constexpr float kGravityMps2 = 9.80665f;

SensorSnapshot g_snap = {};

// Non-blocking per-sensor schedule timestamps
uint32_t g_last_mpu_ms   = 0;
uint32_t g_last_max_ms   = 0;
uint32_t g_last_ina_ms   = 0;
uint32_t g_prev_temp_ms  = 0;
uint32_t g_prev_volt_ms  = 0;
float    g_prev_temp_c   = NAN;
float    g_prev_volt_v   = NAN;

// Static circular window for MPU6050 vibration RMS calculation
float    g_mag_window[VIBRATION_WINDOW_SIZE] = {0.0f};
uint8_t  g_mag_index = 0;
uint8_t  g_mag_count = 0;

// Simulation state
SimProfile g_sim_profile = SIM_PROFILE_NORMAL;
#if BLACKBOX_SIMULATED_SENSORS
float      g_drift_factor = 0.0f;   // For GRADUAL_DRIFT profile (0.0 → 1.0 over time)
#endif

#if !BLACKBOX_SIMULATED_SENSORS
  #if ENABLE_MAX6675
    MAX6675 g_thermocouple(PIN_MAX6675_SCK, PIN_MAX6675_CS, PIN_MAX6675_SO);
  #endif

bool i2cDevicePresent(uint8_t addr) {
    Wire.beginTransmission(addr);
    return (Wire.endTransmission() == 0);
}

bool i2cWriteReg8(uint8_t addr, uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(val);
    return (Wire.endTransmission() == 0);
}

bool i2cWriteReg16(uint8_t addr, uint8_t reg, uint16_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(static_cast<uint8_t>((val >> 8) & 0xFF));
    Wire.write(static_cast<uint8_t>(val & 0xFF));
    return (Wire.endTransmission() == 0);
}

bool i2cReadReg16(uint8_t addr, uint8_t reg, uint16_t* out_val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission(true) != 0) return false;
    if (Wire.requestFrom(addr, static_cast<uint8_t>(2), static_cast<uint8_t>(true)) != 2) {
        return false;
    }
    const uint8_t hi = static_cast<uint8_t>(Wire.read());
    const uint8_t lo = static_cast<uint8_t>(Wire.read());
    *out_val = static_cast<uint16_t>((static_cast<uint16_t>(hi) << 8) | lo);
    return true;
}

bool mpu6050RawInit() {
    if (!i2cWriteReg8(MPU6050_I2C_ADDR, 0x6B, 0x00)) return false; // Wake from sleep
    delay(20);
    if (!i2cWriteReg8(MPU6050_I2C_ADDR, 0x1C, 0x00)) return false; // ±2 g (LSB = 16384, universal default)
    if (!i2cWriteReg8(MPU6050_I2C_ADDR, 0x1B, 0x00)) return false; // ±250 deg/s
    if (!i2cWriteReg8(MPU6050_I2C_ADDR, 0x1A, 0x03)) return false; // DLPF 44 Hz
    return true;
}

bool mpu6050RawReadAccelG(float* ax, float* ay, float* az) {
    Wire.beginTransmission(MPU6050_I2C_ADDR);
    Wire.write(0x3B); // ACCEL_XOUT_H
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<uint8_t>(MPU6050_I2C_ADDR),
                         static_cast<uint8_t>(6),
                         static_cast<uint8_t>(true)) != 6) {
        return false;
    }
    const int16_t rx = static_cast<int16_t>((Wire.read() << 8) | Wire.read());
    const int16_t ry = static_cast<int16_t>((Wire.read() << 8) | Wire.read());
    const int16_t rz = static_cast<int16_t>((Wire.read() << 8) | Wire.read());
    // ±2 g range -> 16384 LSB/g (matches SensorBLE.ino and clone MPU6050s)
    *ax = static_cast<float>(rx) / 16384.0f;
    *ay = static_cast<float>(ry) / 16384.0f;
    *az = static_cast<float>(rz) / 16384.0f;
    return true;
}

bool ina219RawInit() {
    if (!i2cDevicePresent(INA219_I2C_ADDR)) return false;
    // 32V / 2A calibration (cal = 4096 -> 0.1 mA/bit)
    if (!i2cWriteReg16(INA219_I2C_ADDR, 0x05, 4096)) return false;
    // Config: 32V range, gain /8 (320 mV), 12-bit bus & shunt, continuous
    if (!i2cWriteReg16(INA219_I2C_ADDR, 0x00, 0x399F)) return false;
    return true;
}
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
    g_snap.accel_err     = SENSOR_ERR_NOT_INITIALIZED;
    g_snap.power_w       = NAN;
    g_snap.temp_rate_c_s = 0.0f;
    g_snap.volt_rate_v_s = 0.0f;
    g_prev_temp_ms       = 0;
    g_prev_volt_ms       = 0;
    g_prev_temp_c        = NAN;
    g_prev_volt_v        = NAN;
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
    Wire.setClock(100000); // 100 kHz is reliable across jumper wires and all clones
#if ENABLE_GPIO34_VOLTAGE_FALLBACK
    pinMode(PIN_VOLTAGE_ADC, INPUT);
    analogReadResolution(12);
#endif

  #if ENABLE_MAX6675
    // MAX6675 has no begin(); verify initial read after power-up
    g_snap.max6675_ready = true;
    BB_LOGLN("[SENSOR] MAX6675 configured on software SPI.");
  #else
    g_snap.max6675_ready = false;
    g_snap.temp_err = SENSOR_ERR_DISABLED;
  #endif

  #if ENABLE_MPU6050
    if (mpu6050RawInit()) {
        g_snap.mpu6050_ready = true;
        BB_LOGLN("[SENSOR] MPU6050 initialized via I2C (0x68, 2G, 44Hz DLPF).");
    } else {
        g_snap.mpu6050_ready = false;
        g_snap.vib_err = SENSOR_ERR_DISCONNECTED;
        g_snap.accel_err = SENSOR_ERR_DISCONNECTED;
        BB_LOGLN("[SENSOR] ERROR: MPU6050 not detected on I2C (0x68).");
    }
  #else
    g_snap.mpu6050_ready = false;
    g_snap.vib_err = SENSOR_ERR_DISABLED;
    g_snap.accel_err = SENSOR_ERR_DISABLED;
  #endif

  #if ENABLE_INA219
    if (ina219RawInit()) {
        g_snap.ina219_ready = true;
        BB_LOGLN("[SENSOR] INA219 initialized via I2C (0x40, 32V/2A calibration).");
    } else {
        g_snap.ina219_ready = false;
        g_snap.volt_err = ENABLE_GPIO34_VOLTAGE_FALLBACK ? SENSOR_OK : SENSOR_ERR_DISCONNECTED;
        g_snap.curr_err = SENSOR_ERR_DISCONNECTED;
        BB_LOGLN(ENABLE_GPIO34_VOLTAGE_FALLBACK
                 ? "[SENSOR] INA219 not found on I2C (0x40) — using GPIO34 ADC voltage fallback."
                 : "[SENSOR] ERROR: INA219 not detected on I2C (0x40).");
    }
  #else
    g_snap.ina219_ready = false;
    g_snap.volt_err = ENABLE_GPIO34_VOLTAGE_FALLBACK ? SENSOR_OK : SENSOR_ERR_DISABLED;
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
    // Update drift factor (ramps from 0 → 1 over ~60 s at 4 Hz when in GRADUAL_DRIFT)
    if (g_sim_profile == SIM_PROFILE_GRADUAL_DRIFT) {
        g_drift_factor += 0.00417f;  // ≈ 60 s to reach 1.0 at 250 ms sample interval
        if (g_drift_factor > 1.0f) g_drift_factor = 1.0f;
    } else {
        g_drift_factor = 0.0f;
    }

    const float sim_load = 0.5f + 0.3f * sinf(t_sec * 0.15f);
    if (g_sim_profile == SIM_PROFILE_ANOMALY_THERMAL_VIB || g_sim_profile == SIM_PROFILE_SIM_OVERHEAT) {
        // 12V car engine: elevated temp 105-115°C (overheat zone)
        *out_temp_c = 107.0f + 4.0f * sinf(t_sec * 0.7f);
    } else if (g_sim_profile == SIM_PROFILE_ANOMALY_ALL_FEATURES) {
        *out_temp_c = 112.0f + 2.0f * sinf(t_sec * 0.5f);
    } else if (g_sim_profile == SIM_PROFILE_GRADUAL_DRIFT) {
        // Drift from normal (75°C) → anomaly (115°C)
        *out_temp_c = 75.0f + g_drift_factor * 40.0f + 0.6f * sinf(t_sec * 0.25f);
    } else {
        // Normal operating engine temp coupled with driving load: ~74–88°C
        *out_temp_c = 70.0f + 22.0f * sim_load + 1.0f * sinf(t_sec * 0.6f);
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
    const float sim_load = 0.5f + 0.3f * sinf(t_sec * 0.15f);
    float sim_vib   = 0.05f + 0.50f * sim_load + 0.02f * sinf(t_sec * 1.3f);
    float sim_accel = 1.0f + 0.08f * (sim_load - 0.5f) + 0.015f * sinf(t_sec * 1.7f);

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

    float ax = 0.0f, ay = 0.0f, az = 0.0f;
    if (!mpu6050RawReadAccelG(&ax, &ay, &az)) {
        *out_vib_g = NAN;
        *out_accel_mag_g = NAN;
        *out_err = SENSOR_ERR_DISCONNECTED;
        return false;
    }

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
    const float sim_load = 0.5f + 0.3f * sinf(t_sec * 0.15f);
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
        // Normal car 12V coupled with load: alternator charging ~13.8–14.1V
        *out_voltage_v = 14.2f - 0.5f * sim_load + 0.04f * sinf(t_sec * 0.8f);
    }
    *out_err = SENSOR_OK;
    return true;
#else
  float load_v = NAN;
  #if ENABLE_INA219
    if (g_snap.ina219_ready) {
        uint16_t raw_bus = 0, raw_shunt = 0;
        if (!i2cReadReg16(INA219_I2C_ADDR, 0x02, &raw_bus) ||
            !i2cReadReg16(INA219_I2C_ADDR, 0x01, &raw_shunt)) {
            *out_voltage_v = NAN;
            *out_err = SENSOR_ERR_DISCONNECTED;
            return false;
        }
        const float bus_v   = static_cast<float>((raw_bus >> 3) * 4U) * 0.001f;
        const float shunt_v = static_cast<float>(static_cast<int16_t>(raw_shunt)) * 0.00001f;
        load_v = bus_v + shunt_v;
    }
  #endif
  if (!g_snap.ina219_ready) {
  #if ENABLE_GPIO34_VOLTAGE_FALLBACK
    uint32_t adc_sum = 0;
    for (uint8_t i = 0; i < 10; ++i) {
        adc_sum += static_cast<uint32_t>(analogRead(PIN_VOLTAGE_ADC));
        delayMicroseconds(250);
    }
    load_v = (static_cast<float>(adc_sum) * 0.00040293f) * VOLTAGE_ADC_CAL;
  #else
    *out_voltage_v = NAN;
    *out_err = ENABLE_INA219 ? SENSOR_ERR_NOT_INITIALIZED : SENSOR_ERR_DISABLED;
    return false;
  #endif
  }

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
}

bool readCurrent(float* out_current_a, SensorErrorCode* out_err) {
    if (!out_current_a || !out_err) {
        return false;
    }

#if BLACKBOX_SIMULATED_SENSORS
    const float t_sec = static_cast<float>(millis()) * 0.001f;
    const float sim_load = 0.5f + 0.3f * sinf(t_sec * 0.15f);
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
        // Normal car load coupled with driving load: ~5.5–14.5A
        *out_current_a = 2.5f + 15.0f * sim_load + 0.4f * sinf(t_sec * 1.1f);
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

    uint16_t raw_curr = 0;
    if (!i2cReadReg16(INA219_I2C_ADDR, 0x04, &raw_curr)) {
        *out_current_a = NAN;
        *out_err = SENSOR_ERR_DISCONNECTED;
        return false;
    }
    const float current_a = static_cast<float>(static_cast<int16_t>(raw_curr)) * 0.0001f;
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
           isFiniteFloat(snap.accel_mag_g) &&
           isFiniteFloat(snap.voltage_v) &&
           isFiniteFloat(snap.current_a);
}

bool validateSensorDataMinimum(const SensorSnapshot& snap) {
    if ((snap.valid_flags & SENSOR_FLAG_MIN_REQUIRED) != SENSOR_FLAG_MIN_REQUIRED) {
        return false;
    }
    return isFiniteFloat(snap.temperature_c) &&
           isFiniteFloat(snap.vibration_g) &&
           isFiniteFloat(snap.voltage_v);
}

uint8_t countValidFeatures(const SensorSnapshot& snap) {
    uint8_t count = 0;
    if (snap.valid_flags & SENSOR_FLAG_TEMP_VALID)  count++;
    if (snap.valid_flags & SENSOR_FLAG_VIB_VALID)   count++;
    if (snap.valid_flags & SENSOR_FLAG_ACCEL_VALID) count++;
    if (snap.valid_flags & SENSOR_FLAG_VOLT_VALID)  count++;
    if (snap.valid_flags & SENSOR_FLAG_CURR_VALID)  count++;
    return count;
}

void sensorManagerUpdate(uint32_t now_ms) {
    bool updated_any = false;

    // 1. MPU6050 vibration & accel_mag (50 Hz)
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
        }
        const bool accel_ok = isFiniteFloat(mag_g) &&
                              mag_g >= LIMIT_ACCEL_MAG_MIN_G &&
                              mag_g <= LIMIT_ACCEL_MAG_MAX_G;
        setFlag(g_snap.valid_flags, SENSOR_FLAG_ACCEL_VALID, accel_ok);
        if (accel_ok) {
            g_snap.accel_mag_g = mag_g;
            g_snap.accel_err   = SENSOR_OK;
        } else {
            g_snap.accel_err   = err;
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
            if (isFiniteFloat(g_prev_temp_c) && now_ms > g_prev_temp_ms) {
                const float dt_s = static_cast<float>(now_ms - g_prev_temp_ms) * 0.001f;
                g_snap.temp_rate_c_s = (temp_c - g_prev_temp_c) / dt_s;
            }
            g_prev_temp_c        = temp_c;
            g_prev_temp_ms       = now_ms;
            g_snap.temperature_c = temp_c;
        }
        updated_any = true;
    }

    // 3. INA219 voltage & current (10 Hz, read independently)
    if (static_cast<uint32_t>(now_ms - g_last_ina_ms) >= INTERVAL_INA219_MS) {
        g_last_ina_ms = now_ms;

        float volt_v = NAN;
        SensorErrorCode v_err = SENSOR_OK;
        const bool v_ok = readVoltage(&volt_v, &v_err);
        g_snap.volt_err = v_err;
        setFlag(g_snap.valid_flags, SENSOR_FLAG_VOLT_VALID, v_ok);
        if (v_ok) {
            if (isFiniteFloat(g_prev_volt_v) && now_ms > g_prev_volt_ms) {
                const float dt_s = static_cast<float>(now_ms - g_prev_volt_ms) * 0.001f;
                g_snap.volt_rate_v_s = (volt_v - g_prev_volt_v) / dt_s;
            }
            g_prev_volt_v    = volt_v;
            g_prev_volt_ms   = now_ms;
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

        g_snap.power_w = ((g_snap.valid_flags & SENSOR_FLAG_VOLT_VALID) &&
                          (g_snap.valid_flags & SENSOR_FLAG_CURR_VALID))
                             ? (g_snap.voltage_v * g_snap.current_a)
                             : NAN;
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
        case SENSOR_ERR_I2C_TIMEOUT:     return "I2C_TIMEOUT";
        case SENSOR_ERR_CRC_FAIL:        return "CRC_FAIL";
        default:                         return "UNKNOWN";
    }
}

void sensorManagerSetSimProfile(SimProfile profile) {
    g_sim_profile = profile;
}

SimProfile sensorManagerGetSimProfile() {
    return g_sim_profile;
}