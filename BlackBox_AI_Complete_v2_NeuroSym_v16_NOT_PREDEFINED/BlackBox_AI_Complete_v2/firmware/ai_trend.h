#ifndef AI_TREND_H
#define AI_TREND_H

#include <stdint.h>
#include <stdbool.h>
#include "blackbox_config.h"
#include "ai_confidence.h"

// ============================================================================
// AI TREND DETECTION MODULE
//
// Maintains a rolling window of the last AI_TREND_WINDOW_SIZE inference results.
// Detects:
//   - Rising / Falling / Unstable MSE trends
//   - Rate-of-change anomaly (sudden MSE spike)
//   - Per-feature drift (slow normalization drift toward out-of-range)
//   - Intermittent anomaly pattern (alternating normal/anomaly frames)
// ============================================================================

struct TrendSnapshot {
    float    mse;                               // MSE at this inference step
    float    input_norm[AI_FEATURE_COUNT];      // Normalized feature values
    bool     was_anomaly;                       // Was this step an anomaly?
    uint32_t timestamp_ms;                      // Uptime at time of inference
};

struct TrendReport {
    TrendDirection direction;         // Overall MSE trend direction
    float          mse_slope;         // Estimated MSE change per inference step (linear fit)
    float          mse_variance;      // Variance of MSE in window
    float          mse_min;           // Minimum MSE in window
    float          mse_max;           // Maximum MSE in window
    float          mse_mean;          // Mean MSE in window

    // Per-feature drift (normalized value drift rate per step)
    float          feature_slope[AI_FEATURE_COUNT]; // Positive = drifting up

    bool           roc_spike_detected;    // Rate-of-change threshold exceeded
    float          roc_last;              // Most recent MSE step change
    bool           intermittent_fault;    // Alternating anomaly pattern detected
    bool           cusum_drift_detected;  // Sustained low-level drift via one-sided CUSUM
    float          cusum_score;           // Cumulative residual drift score
    uint8_t        anomaly_count;         // Anomaly frames in current window
    uint8_t        window_fill;           // How many slots are populated (0..AI_TREND_WINDOW_SIZE)
};

// Lifecycle
void aiTrendInit();
void aiTrendSetThreshold(float threshold);

// Push the latest inference data into the rolling window
void aiTrendPush(float mse,
                 const float* input_norm,
                 bool was_anomaly,
                 uint32_t timestamp_ms);

// Compute and return the current trend report (uses filled window only)
TrendReport aiTrendCompute();

// Convenience: returns true if the current trend direction is RISING
bool aiTrendIsRising();

// Convenience: returns true if any per-feature drift exceeds AI_TREND_SENSOR_DRIFT_MAX
bool aiTrendHasSensorDrift();

// Returns index of the most-drifting feature (or 255 if no drift)
uint8_t aiTrendGetMostDriftingFeature();

// Reset the entire rolling window (call when system recovers or mode changes)
void aiTrendReset();

// Read-only access to the last computed report
const TrendReport& aiTrendGetLastReport();

#endif // AI_TREND_H
