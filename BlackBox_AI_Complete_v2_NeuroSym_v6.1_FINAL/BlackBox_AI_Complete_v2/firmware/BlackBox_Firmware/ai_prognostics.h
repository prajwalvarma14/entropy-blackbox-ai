#ifndef AI_PROGNOSTICS_H
#define AI_PROGNOSTICS_H

#include <stdint.h>
#include <stdbool.h>
#include "blackbox_config.h"
#include "sensor_manager.h"

// ============================================================================
// AI PROGNOSTICS ENGINE — Recursive 2-State Kalman Tracker & RUL Predictor
//
// Tracks smoothed physical states + velocities (dx/dt) for:
//   - Engine/Coolant Temperature (°C, °C/s) -> Time-To-Overheat (105°C)
//   - Battery / Alternator Voltage (V, V/s) -> Time-To-Undervoltage (11.5V)
//   - Vibration RMS (g, g/s)                -> Time-To-Severe (0.75g)
//   - Ensemble Reconstruction MSE (mse/s)   -> Time-To-Threshold Crossing
//
// Zero dynamic allocation. ~140 B static state.
// ============================================================================

struct PrognosisReport {
    bool        valid;
    float       temp_vel_c_s;       // Kalman-estimated temperature rate (°C/s)
    float       volt_vel_v_s;       // Kalman-estimated voltage rate (V/s)
    float       vib_vel_g_s;        // Kalman-estimated vibration rate (g/s)
    float       mse_vel_per_s;      // Kalman-estimated MSE rate (/s)

    // Estimated seconds until critical limit (NAN if stable/safe, 0 if breached)
    float       ttf_temp_sec;
    float       ttf_volt_sec;
    float       ttf_vib_sec;
    float       ttf_mse_sec;
    float       ttf_min_sec;        // Earliest predicted critical horizon
    const char* limiting_domain;    // "temperature", "voltage", "vibration", "mse", "none"
    bool        imminent_warning;   // True if ttf_min_sec < 180s and slope significant
};

void aiPrognosticsInit();
void aiPrognosticsReset();
void aiPrognosticsSetBaselines(float temp_baseline_c, bool active);

PrognosisReport aiPrognosticsUpdate(
    const SensorSnapshot& snap,
    float mse,
    float mse_threshold,
    uint32_t now_ms
);

const PrognosisReport& aiPrognosticsGetLastReport();

#endif // AI_PROGNOSTICS_H
