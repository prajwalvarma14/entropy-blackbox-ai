#ifndef AI_CONFIDENCE_H
#define AI_CONFIDENCE_H

#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include "blackbox_config.h"

// ============================================================================
// AI CONFIDENCE & ANOMALY GRADING SYSTEM
//
// This module translates raw MSE values into human-readable severity grades,
// normalized confidence scores, and actionable recommendation strings.
// All functions are pure (no side effects, no global state).
// ============================================================================

// Anomaly severity grade based on MSE / threshold ratio
enum AnomalyGrade : uint8_t {
    GRADE_NORMAL   = 0,  // MSE < threshold
    GRADE_LOW      = 1,  // 1.0x - 1.5x threshold (soft anomaly, monitor)
    GRADE_MEDIUM   = 2,  // 1.5x - 3.0x threshold (investigate soon)
    GRADE_HIGH     = 3,  // 3.0x - 6.0x threshold (take action now)
    GRADE_CRITICAL = 4   // > 6.0x threshold (immediate shutdown recommended)
};

// Direction of MSE trend over the recent inference window
enum TrendDirection : uint8_t {
    TREND_STABLE    = 0,  // MSE variance within normal bounds
    TREND_RISING    = 1,  // MSE consistently increasing (deteriorating)
    TREND_FALLING   = 2,  // MSE consistently decreasing (recovering)
    TREND_UNSTABLE  = 3   // High MSE variance (intermittent fault)
};

// Per-feature anomaly contribution analysis
struct FeatureContribution {
    uint8_t  feature_idx;        // 0=temp, 1=vib, 2=accel_mag, 3=volt, 4=curr
    float    sq_err;             // Raw squared error for this feature
    float    contribution_pct;   // Percentage of total MSE contributed by this feature
    bool     is_primary;         // True for the dominant error feature
    bool     is_out_of_range;    // True if normalized value outside [0, 1]
};

// Full confidence report for a single inference result
struct AiConfidenceReport {
    AnomalyGrade  grade;             // Severity grade
    float         confidence;        // [0.0–1.0] certainty of anomaly classification
    float         mse_ratio;         // MSE / threshold ratio (> 1.0 = anomaly)
    float         severity_score;    // [0.0–10.0] human-readable severity index
    bool          rising_trend;      // True if MSE is trending upward
    bool          out_of_range;      // Any feature normalized outside [0, 1]
    uint8_t       out_of_range_mask; // Bitmask of which features are out of range

    // Top-2 contributing features ranked by sq_err
    FeatureContribution top_features[2];
};

// ============================================================================
// PURE FUNCTIONS — no global state
// ============================================================================

// Compute grade from MSE / threshold ratio
inline AnomalyGrade aiComputeGrade(float mse, float threshold) {
    if (threshold <= 0.0f || isnan(mse) || isinf(mse)) {
        return GRADE_NORMAL;
    }
    const float ratio = mse / threshold;
    if (ratio < AI_GRADE_LOW_MULT)      return GRADE_NORMAL;
    if (ratio < AI_GRADE_MEDIUM_MULT)   return GRADE_LOW;
    if (ratio < AI_GRADE_HIGH_MULT)     return GRADE_MEDIUM;
    if (ratio < AI_GRADE_CRITICAL_MULT) return GRADE_HIGH;
    return GRADE_CRITICAL;
}

// Confidence score [0.0–1.0]:
//   - For NORMAL: 1.0 when MSE is very close to 0, decays as MSE approaches threshold
//   - For ANOMALY: 0.5 at onset (threshold crossing), approaches 1.0 as ratio grows
inline float aiComputeConfidence(float mse, float threshold) {
    if (threshold <= 0.0f || isnan(mse) || isinf(mse)) {
        return 0.0f;
    }
    const float ratio = mse / threshold;
    if (ratio < 1.0f) {
        // Normal region: confidence = 1.0 - ratio (high confidence when ratio near 0)
        return 1.0f - ratio;
    }
    // Anomaly region: sigmoid-like ramp from 0.5 at onset to ~1.0 at 5x threshold
    const float excess = ratio - 1.0f;
    const float ramp   = excess / (excess + 2.0f); // asymptotes to 1.0
    return 0.5f + 0.5f * ramp;
}

// Severity score [0.0–10.0] for display:
//   0.0 = perfectly normal, 10.0 = extreme anomaly
inline float aiComputeSeverityScore(float mse, float threshold) {
    if (threshold <= 0.0f || isnan(mse) || isinf(mse) || mse <= 0.0f) {
        return 0.0f;
    }
    const float ratio = mse / threshold;
    if (ratio <= 1.0f) {
        return ratio * 2.0f; // 0.0 to 2.0 in normal region
    }
    // Anomaly region: log-scaled up to 10.0
    const float log_ratio = logf(ratio / 1.0f + 1.0f);
    const float score     = 2.0f + 8.0f * (log_ratio / logf(AI_GRADE_CRITICAL_MULT + 1.0f));
    return (score > 10.0f) ? 10.0f : score;
}

// Build a full confidence report from raw inference data
// sq_err[AI_FEATURE_COUNT]: per-feature squared errors
// input_norm[AI_FEATURE_COUNT]: normalized input features
// mse: mean squared error
// threshold: active anomaly threshold
// rising_trend: set by ai_trend module
inline AiConfidenceReport aiComputeConfidenceReport(
    const float* sq_err,
    const float* input_norm,
    float mse,
    float threshold,
    bool rising_trend)
{
    AiConfidenceReport report = {};
    report.grade          = aiComputeGrade(mse, threshold);
    report.confidence     = aiComputeConfidence(mse, threshold);
    report.mse_ratio      = (threshold > 0.0f) ? (mse / threshold) : 0.0f;
    report.severity_score = aiComputeSeverityScore(mse, threshold);
    report.rising_trend   = rising_trend;

    // Compute total sq_err sum and out-of-range mask
    float total_sq = 0.0f;
    for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
        total_sq += sq_err[i];
        const float norm = input_norm[i];
        if (norm < 0.0f || norm > 1.0f) {
            report.out_of_range      = true;
            report.out_of_range_mask |= (uint8_t)(1U << i);
        }
    }

    // Find top-2 contributing features
    int top1 = 0, top2 = 1;
    if (AI_FEATURE_COUNT >= 2 && sq_err[1] > sq_err[0]) {
        top1 = 1; top2 = 0;
    }
    for (int i = 2; i < AI_FEATURE_COUNT; ++i) {
        if (sq_err[i] > sq_err[top1]) {
            top2 = top1;
            top1 = i;
        } else if (sq_err[i] > sq_err[top2]) {
            top2 = i;
        }
    }

    const float denom = (total_sq > 0.0f) ? total_sq : 1.0f;

    report.top_features[0].feature_idx       = static_cast<uint8_t>(top1);
    report.top_features[0].sq_err            = sq_err[top1];
    report.top_features[0].contribution_pct  = (sq_err[top1] / denom) * 100.0f;
    report.top_features[0].is_primary        = true;
    report.top_features[0].is_out_of_range   = (report.out_of_range_mask >> top1) & 1;

    report.top_features[1].feature_idx       = static_cast<uint8_t>(top2);
    report.top_features[1].sq_err            = sq_err[top2];
    report.top_features[1].contribution_pct  = (sq_err[top2] / denom) * 100.0f;
    report.top_features[1].is_primary        = false;
    report.top_features[1].is_out_of_range   = (report.out_of_range_mask >> top2) & 1;

    return report;
}

// String helpers
inline const char* aiGradeToString(AnomalyGrade g) {
    switch (g) {
        case GRADE_NORMAL:   return "NORMAL";
        case GRADE_LOW:      return "LOW";
        case GRADE_MEDIUM:   return "MEDIUM";
        case GRADE_HIGH:     return "HIGH";
        case GRADE_CRITICAL: return "CRITICAL";
        default:             return "UNKNOWN";
    }
}

inline const char* aiGradeToAction(AnomalyGrade g) {
    switch (g) {
        case GRADE_NORMAL:   return "No action required.";
        case GRADE_LOW:      return "Monitor closely; may be transient.";
        case GRADE_MEDIUM:   return "Investigate the primary error feature soon.";
        case GRADE_HIGH:     return "Take corrective action now.";
        case GRADE_CRITICAL: return "IMMEDIATE SHUTDOWN RECOMMENDED.";
        default:             return "Unknown severity.";
    }
}

inline const char* aiTrendToString(TrendDirection t) {
    switch (t) {
        case TREND_STABLE:   return "STABLE";
        case TREND_RISING:   return "RISING";
        case TREND_FALLING:  return "FALLING";
        case TREND_UNSTABLE: return "UNSTABLE";
        default:             return "UNKNOWN";
    }
}

#endif // AI_CONFIDENCE_H
