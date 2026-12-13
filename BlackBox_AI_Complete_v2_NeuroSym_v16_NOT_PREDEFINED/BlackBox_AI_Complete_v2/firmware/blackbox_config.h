#ifndef BLACKBOX_CONFIG_H
#define BLACKBOX_CONFIG_H

#include <stdint.h>

// ============================================================================
// 1. SENSOR & HARDWARE SIMULATION CONFIGURATION
// ============================================================================
// Set BLACKBOX_SIMULATED_SENSORS to 0 when real sensors are physically wired.
#define BLACKBOX_SIMULATED_SENSORS   0

#define ENABLE_MAX6675               1
#define ENABLE_MPU6050               1
#define ENABLE_INA219                1

// ============================================================================
// 2. GPIO PIN ASSIGNMENTS (ESP32-WROOM-32)
// ============================================================================
#define PIN_I2C_SDA                  21
#define PIN_I2C_SCL                  22

#define PIN_MAX6675_SCK              18
#define PIN_MAX6675_CS               5
#define PIN_MAX6675_SO               19

#define PIN_VOLTAGE_ADC              34
#define VOLTAGE_ADC_CAL              1.00f
#define ENABLE_GPIO34_VOLTAGE_FALLBACK 1

#define PIN_STATUS_LED               2

#define MPU6050_I2C_ADDR             0x68
#define INA219_I2C_ADDR              0x40

// ============================================================================
// 3. VIBRATION FEATURE CALCULATION MODE
// ============================================================================
#define VIBRATION_MODE_RMS_MAG       0
#define VIBRATION_MODE_ABS_MINUS_1G  1
#define BLACKBOX_VIBRATION_MODE      VIBRATION_MODE_RMS_MAG

#define VIBRATION_WINDOW_SIZE        16

// ============================================================================
// 4. ENGINEERING VALIDITY LIMITS (REAL HARDWARE)
// ============================================================================
#define LIMIT_TEMP_MIN_C             (-10.0f)
#define LIMIT_TEMP_MAX_C             (600.0f)

#define LIMIT_VIBRATION_MIN_G        (0.0f)
#define LIMIT_VIBRATION_MAX_G        (16.0f)

#define LIMIT_ACCEL_MAG_MIN_G        (0.0f)
#define LIMIT_ACCEL_MAG_MAX_G        (20.0f)

#define LIMIT_VOLTAGE_MIN_V          (0.0f)
#define LIMIT_VOLTAGE_MAX_V          (26.0f)

#define LIMIT_CURRENT_MIN_A          (-5.0f)
#define LIMIT_CURRENT_MAX_A          (30.0f)

// ============================================================================
// 5. NON-BLOCKING SCHEDULING INTERVALS (milliseconds)
// ============================================================================
#define INTERVAL_MPU6050_MS          20UL      // 50 Hz vibration sampling
#define INTERVAL_MAX6675_MS          250UL     // 4 Hz thermocouple
#define INTERVAL_INA219_MS           100UL     // 10 Hz voltage & current (improved)
#define INTERVAL_AI_INFERENCE_MS     500UL     // 2 Hz anomaly inference
#define INTERVAL_BLE_STATUS_MS       1000UL    // 1 Hz live status telemetry
#define INTERVAL_HEARTBEAT_LED_MS    500UL     // LED blink cadence
#define INTERVAL_TREND_UPDATE_MS     2000UL    // 0.5 Hz trend analysis

// ============================================================================
// 6. TINYML MODEL & ANOMALY DETECTION SETTINGS
// ============================================================================
// 5-feature INT8 Masked Denoising Autoencoder: [temp_c, vibration_g, accel_mag_g, voltage_v, current_a]
// Architecture: 5 -> 24 -> 8 -> 24 -> 5  (bare-metal INT8, zero TFLM runtime overhead)
#define AI_ANOMALY_THRESHOLD_DEFAULT  0.009496f
#define AI_ANOMALY_THRESHOLD_MIN      0.001000f   // Hard floor: prevent false zero thresholds
#define AI_ANOMALY_THRESHOLD_MAX      0.250000f   // Hard ceiling: prevent absurd thresholds
#define AI_TENSOR_ARENA_BYTES         64          // Stack scratch only (2 * 32 int8 buffers)
#define AI_FEATURE_COUNT              5           // temp, vibration, accel_mag, voltage, current

// Temporal alert filter: consecutive ANOMALY frames required before BLE alert.
// Set to 2 for real hardware (1-second debounce at 2 Hz). Keep 1 for simulation.
#define AI_ALERT_CONSECUTIVE_COUNT    2

// Cooldown between duplicate BLE anomaly alerts
#define BLE_ALERT_COOLDOWN_MS         2000UL

// ============================================================================
// 7. ANOMALY CONFIDENCE & GRADING THRESHOLDS
// ============================================================================
// MSE multiples of the base threshold define confidence grade severity.
// Grade = MSE / AI_ANOMALY_THRESHOLD:
//   < 1.0x  -> NORMAL
//   1.0-1.5x -> LOW     (soft anomaly, may be transient)
//   1.5-3.0x -> MEDIUM  (requires monitoring)
//   3.0-6.0x -> HIGH    (take action)
//   > 6.0x   -> CRITICAL (immediate shutdown recommended)
#define AI_GRADE_LOW_MULT             1.0f
#define AI_GRADE_MEDIUM_MULT          1.5f
#define AI_GRADE_HIGH_MULT            3.0f
#define AI_GRADE_CRITICAL_MULT        6.0f

// Confidence score [0.0 - 1.0]: minimum model output confidence to trust inference
#define AI_MIN_CONFIDENCE             0.0f   // Always report; confidence is advisory

// ============================================================================
// 8. TREND DETECTION SETTINGS
// ============================================================================
// Rolling window size for rate-of-change and trend analysis.
#define AI_TREND_WINDOW_SIZE          10     // Last 10 inference cycles (5 seconds at 2 Hz)

// Rate-of-change anomaly: flag if MSE increases by this much per inference step
#define AI_TREND_ROC_THRESHOLD        0.003f

// Sensor drift detection: flag if a feature normalized value drifts > this per step
#define AI_TREND_SENSOR_DRIFT_MAX     0.05f

// ============================================================================
// 9. RUNTIME CALIBRATION SETTINGS
// ============================================================================
// Calibration mode: collect N inference cycles on confirmed-normal operation
// then set threshold to 99.5th percentile of observed MSE values.
#define CALIBRATION_MIN_SAMPLES       60     // 30 seconds at 2 Hz
#define CALIBRATION_MAX_SAMPLES       120    // 1 minute at 2 Hz (saves SRAM & stack)
#define CALIBRATION_PERCENTILE        99.5f  // Target false-positive rate ~0.5%
#define CALIBRATION_SAFETY_MULTIPLIER 1.20f  // Add 20% safety margin on top

// NVS namespace and key for persisted threshold
#define NVS_NAMESPACE                 "blackbox"
#define NVS_KEY_THRESHOLD             "threshold"
#define NVS_KEY_BIAS_CORR             "biascorr"
#define NVS_KEY_LATENT_STATS          "latstat"
#define NVS_KEY_EVENT_RING            "evtring"
#define NVS_KEY_BOOT_COUNT            "bootcnt"

// ============================================================================
// 10. BLACK-BOX EVENT BUFFER & ASSISTANT LIMITS
// ============================================================================
#define BLACKBOX_EVENT_CAPACITY       32         // Circular buffer in RAM (saves ~2.2 KB SRAM)
#define ASSISTANT_MAX_QUESTION_LEN    200         // Increased for natural language
#define ASSISTANT_MAX_ANSWER_LEN      420         // Matches BLE TX buffer

// ============================================================================
// 11. BLE CONFIGURATION (Nordic UART Service UUIDs)
// ============================================================================
#define BLE_DEVICE_NAME               "BLACKBOX_ESP32"
#define BLE_SERVICE_UUID              "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define BLE_CHAR_RX_UUID              "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"
#define BLE_CHAR_TX_UUID              "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"

#define BLE_PREFERRED_MTU             247
#define BLE_RX_BUFFER_SIZE            256
#define BLE_TX_BUFFER_SIZE            420

// ============================================================================
// 12. AI BOOT SELF-TEST
// ============================================================================
// A known-normal input vector is fed through the model at boot to verify
// the inference pipeline is functioning correctly.
// Self-test passes if MSE < AI_SELF_TEST_MSE_CEILING.
// Self-test input: [75°C, 0.08g, 1.00g, 13.9V, 6.5A] — mid-range car normal
#define AI_SELF_TEST_ENABLED          1
#define AI_SELF_TEST_MSE_CEILING      0.05f    // If MSE > this, model output is suspect

// ============================================================================
// 13. ANOMALY RATE TRACKER
// ============================================================================
// Rolling window (last N inferences) anomaly rate. Used for trending analysis.
#define ANOMALY_RATE_WINDOW           20       // Last 20 inferences (~10 seconds at 2Hz)
#define ANOMALY_RATE_ALERT_PCT        25.0f    // Alert if >25% of recent frames are anomalies

// ============================================================================
// 14. DEBUG LOGGING
// ============================================================================
#define BLACKBOX_DEBUG_SERIAL         1
#define SERIAL_BAUD_RATE              115200

#if BLACKBOX_DEBUG_SERIAL
  #define BB_LOGF(fmt, ...) Serial.printf(fmt, ##__VA_ARGS__)
  #define BB_LOGLN(msg)     Serial.println(msg)
#else
  #define BB_LOGF(fmt, ...) ((void)0)
  #define BB_LOGLN(msg)     ((void)0)
#endif

#endif // BLACKBOX_CONFIG_H
