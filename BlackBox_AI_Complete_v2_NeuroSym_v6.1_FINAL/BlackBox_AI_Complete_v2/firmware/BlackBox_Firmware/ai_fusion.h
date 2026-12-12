#ifndef AI_FUSION_H
#define AI_FUSION_H

#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include "blackbox_config.h"
#include "ai_confidence.h"

// ============================================================================
// AI SENSOR FUSION LAYER
//
// Combines raw sensor readings and AI inference results to detect compound
// fault patterns that single-feature analysis may miss.
//
// Fusion rules (car domain):
//   1. THERMAL-VIBRATION COUPLING: High temp + high vibration together
//      suggests engine mount failure, bearing failure, or head warp.
//   2. BATTERY-ALTERNATOR COUPLING: Low voltage + high current together
//      suggests alternator overloaded or failing under heavy electrical load.
//   3. THERMAL-ELECTRICAL COUPLING: Rising temp + rising current
//      suggests electrical fire risk or cooling fan motor failure.
//   4. SUSPENSION SHOCK: accel_mag spikes with high vibration
//      suggests pothole impact, broken suspension, or tyre blowout.
//   5. POWER ANOMALY: computed power (V*I) outside expected range
//      flags electrical efficiency loss.
//
// All functions are pure (no global state). Computed at every inference cycle.
// ============================================================================

// Fusion alert codes (bitmask — multiple can fire simultaneously)
constexpr uint8_t FUSION_ALERT_NONE               = 0x00;
constexpr uint8_t FUSION_ALERT_THERMAL_VIB        = 0x01; // temp+vib both elevated
constexpr uint8_t FUSION_ALERT_BATT_ALTERNATOR    = 0x02; // low volt + high current
constexpr uint8_t FUSION_ALERT_THERMAL_ELECTRICAL = 0x04; // temp + current rising together
constexpr uint8_t FUSION_ALERT_SUSPENSION_SHOCK   = 0x08; // accel_mag spike + vibration
constexpr uint8_t FUSION_ALERT_POWER_ANOMALY      = 0x10; // computed power outside bounds

// Fusion context report (zero overhead — all computed inline)
struct FusionReport {
    uint8_t  alert_mask;             // Bitmask of active FUSION_ALERT_* flags
    bool     any_active;             // Quick check: any fusion alert?
    float    thermal_vib_index;      // 0.0–1.0: coupling strength (temp×vib co-activation)
    float    batt_load_stress;       // 0.0–1.0: battery stress = (1 - V_norm) * I_norm
    float    power_w;                // Computed power in Watts
    float    power_ratio;            // power_w / FUSION_NORMAL_POWER_MAX
    uint8_t  dominant_alert;         // Highest-priority single alert (LSB-first)
    const char* dominant_label;      // Human-readable label for dominant alert
};

// Fusion configuration thresholds (tuned for 12V car domain)
// Temperatures are raw °C; voltage/current are raw values
#ifndef FUSION_TEMP_ELEVATED_C
  #define FUSION_TEMP_ELEVATED_C         95.0f   // Engine is running hot
#endif
#ifndef FUSION_TEMP_CRITICAL_C
  #define FUSION_TEMP_CRITICAL_C        105.0f   // Overheat threshold
#endif
#ifndef FUSION_VIB_ELEVATED_G
  #define FUSION_VIB_ELEVATED_G          0.35f   // Vibration above normal idle
#endif
#ifndef FUSION_VIB_SEVERE_G
  #define FUSION_VIB_SEVERE_G            0.60f   // Severe vibration
#endif
#ifndef FUSION_ACCEL_SHOCK_G
  #define FUSION_ACCEL_SHOCK_G           1.25f   // Shock above 1g+tolerance = impact
#endif
#ifndef FUSION_VOLT_LOW_V
  #define FUSION_VOLT_LOW_V             12.0f   // Battery low (discharged)
#endif
#ifndef FUSION_VOLT_HIGH_V
  #define FUSION_VOLT_HIGH_V            14.9f   // Alternator overcharging
#endif
#ifndef FUSION_CURR_HIGH_A
  #define FUSION_CURR_HIGH_A            18.0f   // High electrical load
#endif
#ifndef FUSION_NORMAL_POWER_MAX
  #define FUSION_NORMAL_POWER_MAX      200.0f   // 14V × ~14A = max normal power draw
#endif
#ifndef FUSION_POWER_ANOMALY_RATIO
  #define FUSION_POWER_ANOMALY_RATIO     1.4f   // 40% above max = power anomaly
#endif

// ============================================================================
// INLINE FUSION COMPUTATION (zero heap, no globals)
// ============================================================================

inline FusionReport aiFusionCompute(
    float temp_c,       bool temp_valid,
    float vib_g,        bool vib_valid,
    float accel_mag_g,  bool accel_valid,
    float voltage_v,    bool volt_valid,
    float current_a,    bool curr_valid)
{
    FusionReport r = {};
    r.alert_mask     = FUSION_ALERT_NONE;
    r.any_active     = false;
    r.dominant_alert = FUSION_ALERT_NONE;
    r.dominant_label = "none";

    // Compute power (safe even if one is invalid)
    r.power_w = (volt_valid && curr_valid)
        ? (voltage_v * current_a)
        : NAN;
    r.power_ratio = (!isnan(r.power_w) && FUSION_NORMAL_POWER_MAX > 0.0f)
        ? (r.power_w / FUSION_NORMAL_POWER_MAX)
        : 0.0f;

    // ---- Rule 1: Thermal-Vibration Coupling ----
    if (temp_valid && vib_valid) {
        // Normalize each to [0,1] within their elevated range
        const float t_norm = (temp_c   - FUSION_TEMP_ELEVATED_C) /
                             (FUSION_TEMP_CRITICAL_C - FUSION_TEMP_ELEVATED_C);
        const float v_norm = (vib_g    - FUSION_VIB_ELEVATED_G) /
                             (FUSION_VIB_SEVERE_G    - FUSION_VIB_ELEVATED_G);
        const float t_clamped = (t_norm > 0.0f) ? (t_norm < 1.0f ? t_norm : 1.0f) : 0.0f;
        const float v_clamped = (v_norm > 0.0f) ? (v_norm < 1.0f ? v_norm : 1.0f) : 0.0f;
        r.thermal_vib_index = t_clamped * v_clamped;  // Product = both must be elevated
        if (r.thermal_vib_index > 0.09f) {  // Both >30% into elevated zone
            r.alert_mask |= FUSION_ALERT_THERMAL_VIB;
        }
    }

    // ---- Rule 2: Battery-Alternator Stress ----
    if (volt_valid && curr_valid) {
        const float v_stress = (FUSION_VOLT_LOW_V - voltage_v) / FUSION_VOLT_LOW_V;
        const float i_stress = (current_a - FUSION_CURR_HIGH_A) /
                               (LIMIT_CURRENT_MAX_A - FUSION_CURR_HIGH_A);
        const float v_s = (v_stress > 0.0f) ? v_stress : 0.0f;
        const float i_s = (i_stress > 0.0f) ? (i_stress < 1.0f ? i_stress : 1.0f) : 0.0f;
        r.batt_load_stress = v_s * 0.6f + i_s * 0.4f;
        if (voltage_v < FUSION_VOLT_LOW_V && current_a > FUSION_CURR_HIGH_A) {
            r.alert_mask |= FUSION_ALERT_BATT_ALTERNATOR;
        }
    }

    // ---- Rule 3: Thermal-Electrical Coupling (rising temp + high current) ----
    if (temp_valid && curr_valid) {
        if (temp_c > FUSION_TEMP_ELEVATED_C && current_a > FUSION_CURR_HIGH_A) {
            r.alert_mask |= FUSION_ALERT_THERMAL_ELECTRICAL;
        }
    }

    // ---- Rule 4: Suspension Shock ----
    if (accel_valid && vib_valid) {
        if (accel_mag_g > FUSION_ACCEL_SHOCK_G && vib_g > FUSION_VIB_ELEVATED_G) {
            r.alert_mask |= FUSION_ALERT_SUSPENSION_SHOCK;
        }
    }

    // ---- Rule 5: Power Anomaly ----
    if (!isnan(r.power_w)) {
        if (r.power_ratio > FUSION_POWER_ANOMALY_RATIO) {
            r.alert_mask |= FUSION_ALERT_POWER_ANOMALY;
        }
    }

    r.any_active = (r.alert_mask != FUSION_ALERT_NONE);

    // Find dominant alert (priority: THERMAL_VIB > BATT_ALTERNATOR >
    //                      THERMAL_ELECTRICAL > SUSPENSION_SHOCK > POWER_ANOMALY)
    if      (r.alert_mask & FUSION_ALERT_THERMAL_VIB)        {
        r.dominant_alert = FUSION_ALERT_THERMAL_VIB;
        r.dominant_label = "THERMAL+VIBRATION";
    } else if (r.alert_mask & FUSION_ALERT_BATT_ALTERNATOR)  {
        r.dominant_alert = FUSION_ALERT_BATT_ALTERNATOR;
        r.dominant_label = "BATTERY+ALTERNATOR";
    } else if (r.alert_mask & FUSION_ALERT_THERMAL_ELECTRICAL){
        r.dominant_alert = FUSION_ALERT_THERMAL_ELECTRICAL;
        r.dominant_label = "THERMAL+ELECTRICAL";
    } else if (r.alert_mask & FUSION_ALERT_SUSPENSION_SHOCK) {
        r.dominant_alert = FUSION_ALERT_SUSPENSION_SHOCK;
        r.dominant_label = "SUSPENSION SHOCK";
    } else if (r.alert_mask & FUSION_ALERT_POWER_ANOMALY)    {
        r.dominant_alert = FUSION_ALERT_POWER_ANOMALY;
        r.dominant_label = "POWER ANOMALY";
    }

    return r;
}

// Convenience: build from a SensorSnapshot
#ifdef SENSOR_MANAGER_H
inline FusionReport aiFusionFromSnapshot(const SensorSnapshot& snap) {
    return aiFusionCompute(
        snap.temperature_c, (snap.valid_flags & SENSOR_FLAG_TEMP_VALID)  != 0,
        snap.vibration_g,   (snap.valid_flags & SENSOR_FLAG_VIB_VALID)   != 0,
        snap.accel_mag_g,   (snap.valid_flags & SENSOR_FLAG_ACCEL_VALID) != 0,
        snap.voltage_v,     (snap.valid_flags & SENSOR_FLAG_VOLT_VALID)  != 0,
        snap.current_a,     (snap.valid_flags & SENSOR_FLAG_CURR_VALID)  != 0
    );
}
#endif

// String helpers
inline const char* aiFusionAlertToString(uint8_t alert) {
    switch (alert) {
        case FUSION_ALERT_THERMAL_VIB:        return "THERMAL+VIBRATION";
        case FUSION_ALERT_BATT_ALTERNATOR:    return "BATTERY+ALTERNATOR";
        case FUSION_ALERT_THERMAL_ELECTRICAL: return "THERMAL+ELECTRICAL";
        case FUSION_ALERT_SUSPENSION_SHOCK:   return "SUSPENSION SHOCK";
        case FUSION_ALERT_POWER_ANOMALY:      return "POWER ANOMALY";
        case FUSION_ALERT_NONE:               return "NONE";
        default:                              return "MULTI";
    }
}

#endif // AI_FUSION_H
