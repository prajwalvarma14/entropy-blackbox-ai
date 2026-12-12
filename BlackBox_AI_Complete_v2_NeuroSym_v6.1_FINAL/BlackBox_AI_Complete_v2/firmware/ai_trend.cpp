#include "ai_trend.h"

#include <math.h>
#include <string.h>

namespace {

TrendSnapshot g_window[AI_TREND_WINDOW_SIZE];
uint8_t       g_head   = 0;   // Next write slot
uint8_t       g_count  = 0;   // Filled slots [0..AI_TREND_WINDOW_SIZE]
TrendReport   g_last_report = {};
float         g_cusum_score = 0.0f;
float         g_cusum_thr   = AI_ANOMALY_THRESHOLD_DEFAULT;

// Simple linear regression slope over an array of y-values equally spaced x=[0,n-1]
// Returns slope (dy/dx) or 0 if insufficient data.
float computeSlope(const float* y, int n) {
    if (n < 2) {
        return 0.0f;
    }
    // sum_x = n*(n-1)/2, sum_x2 = n*(n-1)*(2n-1)/6
    float sum_x  = 0.0f;
    float sum_x2 = 0.0f;
    float sum_xy = 0.0f;
    float sum_y  = 0.0f;

    for (int i = 0; i < n; ++i) {
        const float xi = static_cast<float>(i);
        sum_x  += xi;
        sum_x2 += xi * xi;
        sum_xy += xi * y[i];
        sum_y  += y[i];
    }
    const float fn    = static_cast<float>(n);
    const float denom = fn * sum_x2 - sum_x * sum_x;
    if (denom == 0.0f) {
        return 0.0f;
    }
    return (fn * sum_xy - sum_x * sum_y) / denom;
}

} // namespace

void aiTrendInit() {
    memset(g_window, 0, sizeof(g_window));
    memset(&g_last_report, 0, sizeof(g_last_report));
    g_head        = 0;
    g_count       = 0;
    g_cusum_score = 0.0f;
    g_cusum_thr   = AI_ANOMALY_THRESHOLD_DEFAULT;
}

void aiTrendSetThreshold(float threshold) {
    if (threshold > 0.0f && !isnan(threshold) && !isinf(threshold)) {
        g_cusum_thr = threshold;
    }
}

void aiTrendPush(float mse,
                 const float* input_norm,
                 bool was_anomaly,
                 uint32_t timestamp_ms) {
    // One-sided CUSUM for sustained slow drift detection
    const float slack = 0.55f * g_cusum_thr;
    float next_cusum  = g_cusum_score + (mse - slack);
    if (next_cusum < 0.0f) {
        next_cusum = 0.0f;
    }
    const float cap_cusum = 10.0f * g_cusum_thr;
    if (next_cusum > cap_cusum) {
        next_cusum = cap_cusum;
    }
    g_cusum_score = next_cusum;
    TrendSnapshot& slot = g_window[g_head];
    slot.mse          = mse;
    slot.was_anomaly  = was_anomaly;
    slot.timestamp_ms = timestamp_ms;
    if (input_norm) {
        for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
            slot.input_norm[i] = input_norm[i];
        }
    }

    g_head = static_cast<uint8_t>((g_head + 1U) % AI_TREND_WINDOW_SIZE);
    if (g_count < AI_TREND_WINDOW_SIZE) {
        g_count++;
    }
}

TrendReport aiTrendCompute() {
    TrendReport report = {};
    report.window_fill = g_count;

    if (g_count < 2) {
        report.direction = TREND_STABLE;
        g_last_report = report;
        return report;
    }

    // Unroll the circular buffer into ordered arrays (oldest first)
    float mse_ordered[AI_TREND_WINDOW_SIZE];
    float feat_ordered[AI_FEATURE_COUNT][AI_TREND_WINDOW_SIZE];
    uint8_t anomaly_count = 0;

    const int start = static_cast<int>((g_head + AI_TREND_WINDOW_SIZE - g_count) % AI_TREND_WINDOW_SIZE);

    float mse_sum = 0.0f, mse_min = 1e9f, mse_max = -1.0f;

    for (int k = 0; k < g_count; ++k) {
        const int idx = (start + k) % AI_TREND_WINDOW_SIZE;
        const TrendSnapshot& s = g_window[idx];
        mse_ordered[k] = s.mse;
        mse_sum        += s.mse;
        if (s.mse < mse_min) mse_min = s.mse;
        if (s.mse > mse_max) mse_max = s.mse;
        if (s.was_anomaly)   anomaly_count++;
        for (int f = 0; f < AI_FEATURE_COUNT; ++f) {
            feat_ordered[f][k] = s.input_norm[f];
        }
    }

    const float mse_mean = mse_sum / static_cast<float>(g_count);

    // MSE variance
    float var_sum = 0.0f;
    for (int k = 0; k < g_count; ++k) {
        const float d = mse_ordered[k] - mse_mean;
        var_sum += d * d;
    }
    const float mse_variance = var_sum / static_cast<float>(g_count);

    // Linear slope of MSE
    const float slope = computeSlope(mse_ordered, g_count);

    // Rate-of-change: last two entries
    float roc_last = 0.0f;
    bool  roc_spike = false;
    if (g_count >= 2) {
        const int last_idx = (static_cast<int>(g_head) + AI_TREND_WINDOW_SIZE - 1) % AI_TREND_WINDOW_SIZE;
        const int prev_idx = (static_cast<int>(g_head) + AI_TREND_WINDOW_SIZE - 2) % AI_TREND_WINDOW_SIZE;
        roc_last  = g_window[last_idx].mse - g_window[prev_idx].mse;
        roc_spike = (roc_last > AI_TREND_ROC_THRESHOLD);
    }

    // Determine trend direction
    TrendDirection direction;
    const float variance_high = AI_TREND_ROC_THRESHOLD * 2.0f;
    if (mse_variance > variance_high * variance_high && anomaly_count > 0 && anomaly_count < g_count) {
        direction = TREND_UNSTABLE;
    } else if (slope > AI_TREND_ROC_THRESHOLD * 0.3f) {
        direction = TREND_RISING;
    } else if (slope < -AI_TREND_ROC_THRESHOLD * 0.3f) {
        direction = TREND_FALLING;
    } else {
        direction = TREND_STABLE;
    }

    // Per-feature drift slopes
    for (int f = 0; f < AI_FEATURE_COUNT; ++f) {
        report.feature_slope[f] = computeSlope(feat_ordered[f], g_count);
    }

    // Intermittent fault: > 30% but < 70% of window was anomaly
    const bool intermittent = (anomaly_count > g_count / 4) && (anomaly_count < (3 * g_count / 4));

    report.direction           = direction;
    report.mse_slope           = slope;
    report.mse_variance        = mse_variance;
    report.mse_min             = mse_min;
    report.mse_max             = mse_max;
    report.mse_mean            = mse_mean;
    report.roc_spike_detected   = roc_spike;
    report.roc_last             = roc_last;
    report.intermittent_fault   = intermittent;
    report.cusum_score          = g_cusum_score;
    report.cusum_drift_detected = (g_cusum_score > (2.5f * g_cusum_thr));
    report.anomaly_count        = anomaly_count;
    report.window_fill          = g_count;

    g_last_report = report;
    return report;
}

bool aiTrendIsRising() {
    return g_last_report.direction == TREND_RISING;
}

bool aiTrendHasSensorDrift() {
    for (int f = 0; f < AI_FEATURE_COUNT; ++f) {
        const float slope = g_last_report.feature_slope[f];
        if (slope > AI_TREND_SENSOR_DRIFT_MAX || slope < -AI_TREND_SENSOR_DRIFT_MAX) {
            return true;
        }
    }
    return false;
}

uint8_t aiTrendGetMostDriftingFeature() {
    float   max_drift = 0.0f;
    uint8_t max_idx   = 255;
    for (int f = 0; f < AI_FEATURE_COUNT; ++f) {
        const float drift = fabsf(g_last_report.feature_slope[f]);
        if (drift > max_drift) {
            max_drift = drift;
            max_idx   = static_cast<uint8_t>(f);
        }
    }
    return (max_drift > AI_TREND_SENSOR_DRIFT_MAX) ? max_idx : 255;
}

void aiTrendReset() {
    memset(g_window, 0, sizeof(g_window));
    memset(&g_last_report, 0, sizeof(g_last_report));
    g_head        = 0;
    g_count       = 0;
    g_cusum_score = 0.0f;
}

const TrendReport& aiTrendGetLastReport() {
    return g_last_report;
}
