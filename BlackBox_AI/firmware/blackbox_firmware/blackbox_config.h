/*
 * BlackBox AI — Firmware Configuration Header
 * =============================================
 * Central constants for the ESP32 firmware build.
 * Mirrors engineering spec Section 3 and Section 4 exactly.
 *
 * DO NOT change kAnomalyThreshold without full Python revalidation
 * (validate_esp32.py T05 must pass after any threshold change).
 */

#ifndef BLACKBOX_CONFIG_H_
#define BLACKBOX_CONFIG_H_

// ---------------------------------------------------------------------------
// Model identity
// ---------------------------------------------------------------------------
#define BLACKBOX_MODEL_VERSION      "v2_wider_12_2_12"
#define BLACKBOX_MODEL_ARCH         "3->12->2->12->3 Autoencoder INT8"
#define BLACKBOX_MODEL_PARAMS       149
#define BLACKBOX_SCHEMA_NOTE        "Full-integer INT8 TFLite, rep-dataset calibrated"

// ---------------------------------------------------------------------------
// Anomaly detection — FROZEN, do NOT change without full revalidation
// ---------------------------------------------------------------------------
static const float kAnomalyThreshold = 0.008533f;

// ---------------------------------------------------------------------------
// Feature ordering — must match Python FEATURE_COLUMNS exactly
//   [0] temperature_c   (°C)
//   [1] vibration_g     (g RMS)
//   [2] voltage_v       (V)
// ---------------------------------------------------------------------------
#define BLACKBOX_NUM_FEATURES       3
#define BLACKBOX_FEAT_TEMPERATURE   0
#define BLACKBOX_FEAT_VIBRATION     1
#define BLACKBOX_FEAT_VOLTAGE       2

// ---------------------------------------------------------------------------
// Tensor arena budget (bytes)
// Profiled against v2_wider_12_2_12_int8.tflite: estimated arena < 4 KB.
// 16 KB allocation provides comfortable headroom.
// Measure interpreter->arena_used_bytes() on boot and report via Serial.
// ---------------------------------------------------------------------------
#define BLACKBOX_TENSOR_ARENA_SIZE  (16 * 1024)

// ---------------------------------------------------------------------------
// Memory spec acceptance limit (T07)
// ---------------------------------------------------------------------------
#define BLACKBOX_MIN_FREE_HEAP_BYTES  (100 * 1024)   // 100 KB spec minimum

// ---------------------------------------------------------------------------
// BLE configuration
// ---------------------------------------------------------------------------
#define BLACKBOX_BLE_DEVICE_NAME    "BlackBox ESP32"
#define BLACKBOX_BLE_SEND_INTERVAL_MS  1000UL    // 1-second live data interval

// Nordic UART Service UUIDs
#define BLACKBOX_BLE_SERVICE_UUID   "6E400001-B5B3-F393-E0A9-E50E24DCCA9E"
#define BLACKBOX_BLE_TX_UUID        "6E400003-B5B3-F393-E0A9-E50E24DCCA9E"
#define BLACKBOX_BLE_RX_UUID        "6E400002-B5B3-F393-E0A9-E50E24DCCA9E"

// ---------------------------------------------------------------------------
// Inference latency target (T06) — microseconds
// ---------------------------------------------------------------------------
#define BLACKBOX_LATENCY_TARGET_US  50000UL      // 50 ms P95 target

// ---------------------------------------------------------------------------
// Firmware phase flag
// Set to 0 to use real sensor drivers; keep at 1 for prototype simulation phase.
// ---------------------------------------------------------------------------
#define BLACKBOX_SIMULATED_SENSORS  1

#endif  // BLACKBOX_CONFIG_H_
