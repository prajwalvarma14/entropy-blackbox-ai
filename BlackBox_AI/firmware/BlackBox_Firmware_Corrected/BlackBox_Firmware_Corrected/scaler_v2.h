#ifndef SCALER_V2_H
#define SCALER_V2_H

// ============================================================================
// FROZEN MIN-MAX SCALER CONSTANTS (5-feature model)
//
// Feature order is FIXED and MUST match training exactly:
//   [0] temperature_c   (°C)
//   [1] vibration_g     (g RMS, rolling window)
//   [2] accel_mag_g     (g, total acceleration magnitude)
//   [3] voltage_v       (V)
//   [4] current_a       (A)
//
// Normalization formula (applied sample-by-sample before inference):
//   x_scaled[i] = (x_raw[i] - kScalerMin[i]) / kScalerRange[i]
//
// Values outside the training range are NOT clipped.
// Out-of-range inputs produce scaled values < 0 or > 1, which intentionally
// drives higher reconstruction error — this IS the anomaly signal.
//
// HOW TO UPDATE THESE VALUES:
//   1. Run calibration mode on real hardware for >= 60 normal cycles.
//   2. Export calibration data via BLE or Serial.
//   3. Run experiment5d.py (or equivalent) on collected normal data.
//   4. Replace the values below with the new computed min/range.
//   5. Update AI_ANOMALY_THRESHOLD_DEFAULT in blackbox_config.h.
//   6. Recompile and flash.
//
// Current values: updated for REAL 12V automotive battery domain.
//   Temperature: engine bay 25–110°C  (cold-start to warm running)
//   Vibration:   0.0–0.8g RMS         (idle to road vibration)
//   Accel Mag:   0.95–1.10g           (1g gravity at rest ± shock)
//   Voltage:     11.5–14.8V           (discharged battery to alternator charging)
//   Current:     0.5–25A              (accessories off to full electrical load)
// Replace with hardware-calibrated values after running "calibrate start" on
// a confirmed-normal vehicle. The calibration engine will update NVS.
// ============================================================================

constexpr int kScalerFeatureCount = 5;

// data_min — per-feature minimum observed in normal operating condition
constexpr float kScalerMin[kScalerFeatureCount] = {
    25.0000000000f,  // [0] temperature_c  min = 25.0 °C  (cold engine at startup)
    0.0100000000f,   // [1] vibration_g    min = 0.010 g  (near-idle vibration floor)
    0.9500000000f,   // [2] accel_mag_g    min = 0.950 g  (1g at rest minus tolerance)
    11.5000000000f,  // [3] voltage_v      min = 11.5 V   (discharged 12V car battery)
    0.5000000000f    // [4] current_a      min = 0.5 A    (minimum quiescent draw)
};

// data_range — per-feature range (max - min) observed in normal operating condition
constexpr float kScalerRange[kScalerFeatureCount] = {
    85.0000000000f,  // [0] temperature_c  range = 85 °C   (25 to 110°C engine range)
    0.7900000000f,   // [1] vibration_g    range = 0.790 g (0.01 to 0.80g normal)
    0.1500000000f,   // [2] accel_mag_g    range = 0.150 g (0.95 to 1.10g at rest)
    3.3000000000f,   // [3] voltage_v      range = 3.3 V   (11.5 to 14.8V)
    24.5000000000f   // [4] current_a      range = 24.5 A  (0.5 to 25A)
};

// ============================================================================
// RUNTIME-CALIBRATED SCALER SUPPORT
// These are populated during boot-time NVS restore or live calibration mode.
// When calibration completes, the system writes these values and uses them
// instead of the frozen compile-time constants above.
// ============================================================================

// Populated at runtime from NVS or live calibration. Zero means "use frozen".
extern float g_calibrated_scaler_min[kScalerFeatureCount];
extern float g_calibrated_scaler_range[kScalerFeatureCount];
extern bool  g_scaler_calibrated;

// Returns the active min for feature i (calibrated if available, else frozen)
inline float scalerGetMin(int i) {
    return (g_scaler_calibrated && g_calibrated_scaler_range[i] > 0.0f)
        ? g_calibrated_scaler_min[i]
        : kScalerMin[i];
}

// Returns the active range for feature i (calibrated if available, else frozen)
inline float scalerGetRange(int i) {
    return (g_scaler_calibrated && g_calibrated_scaler_range[i] > 0.0f)
        ? g_calibrated_scaler_range[i]
        : kScalerRange[i];
}

#endif // SCALER_V2_H
