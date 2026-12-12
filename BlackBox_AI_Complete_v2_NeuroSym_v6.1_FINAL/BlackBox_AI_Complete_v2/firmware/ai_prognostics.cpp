#include "ai_prognostics.h"

#include <math.h>
#include <string.h>

namespace {

constexpr float kLimitTempDefaultC = 105.0f;
constexpr float kLimitVoltLowV     = 11.5f;
constexpr float kLimitVibHighG     = 0.75f;
constexpr float kMinSlopeTempCS    = 0.04f;    // >= 2.4 C/min sustained rise
constexpr float kMinSlopeVoltVS    = 0.015f;   // <= -0.9 V/min sustained drop
constexpr float kMinSlopeVibGS     = 0.005f;   // >= +0.3 g/min sustained climb
constexpr float kMinSlopeMseS      = 0.0004f;
constexpr float kMaxTtfSec         = 3600.0f;

struct Kalman2State {
    bool  initialized;
    float x;
    float v;
    float p00, p01, p10, p11;
    float q_pos;
    float q_vel;
    float r_meas;
};

Kalman2State g_kf_temp = {false, 0, 0, 1, 0, 0, 1, 0.01f, 0.002f, 0.25f};
Kalman2State g_kf_volt = {false, 0, 0, 1, 0, 0, 1, 0.001f, 0.0005f, 0.02f};
Kalman2State g_kf_vib  = {false, 0, 0, 1, 0, 0, 1, 0.0005f, 0.0002f, 0.005f};
Kalman2State g_kf_mse  = {false, 0, 0, 1, 0, 0, 1, 1e-6f, 5e-7f, 1e-4f};

uint32_t        g_prev_ms           = 0U;
bool            g_custom_base_temp  = false;
float           g_temp_baseline_c   = 75.0f;
PrognosisReport g_last_report       = {};

void resetKf(Kalman2State& k, float qp, float qv, float r) {
    k = {false, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, qp, qv, r};
}

void stepKf(Kalman2State& k, float z, float dt_sec) {
    if (isnan(z) || isinf(z)) return;
    if (!k.initialized) {
        k.x = z;
        k.v = 0.0f;
        k.p00 = k.r_meas;
        k.p01 = 0.0f;
        k.p10 = 0.0f;
        k.p11 = k.r_meas;
        k.initialized = true;
        return;
    }

    // Predict step: F = [[1, dt], [0, 1]]
    const float x_pred = k.x + k.v * dt_sec;
    const float v_pred = k.v;
    const float f00 = k.p00 + dt_sec * (k.p10 + k.p01 + dt_sec * k.p11) + k.q_pos;
    const float f01 = k.p01 + dt_sec * k.p11;
    const float f10 = k.p10 + dt_sec * k.p11;
    const float f11 = k.p11 + k.q_vel;

    // Update step: H = [1, 0]
    const float innov = z - x_pred;
    const float s     = f00 + k.r_meas;
    const float inv_s = (s > 1e-9f) ? (1.0f / s) : 0.0f;
    const float k0    = f00 * inv_s;
    const float k1    = f10 * inv_s;

    k.x   = x_pred + k0 * innov;
    k.v   = v_pred + k1 * innov;
    k.p00 = (1.0f - k0) * f00;
    k.p01 = (1.0f - k0) * f01;
    k.p10 = f10 - k1 * f00;
    k.p11 = f11 - k1 * f01;
}

float computeUpperTtf(float val, float vel, float limit, float min_vel) {
    if (val >= limit) return 0.0f;
    if (vel < min_vel) return NAN;
    const float t = (limit - val) / vel;
    return (t > kMaxTtfSec) ? NAN : t;
}

float computeLowerTtf(float val, float vel, float limit, float min_drop_rate) {
    if (val <= limit) return 0.0f;
    if (vel > -min_drop_rate) return NAN;
    const float t = (val - limit) / (-vel);
    return (t > kMaxTtfSec) ? NAN : t;
}

} // namespace

void aiPrognosticsInit() {
    aiPrognosticsReset();
}

void aiPrognosticsReset() {
    resetKf(g_kf_temp, 0.01f,   0.002f,  0.25f);
    resetKf(g_kf_volt, 0.001f,  0.0005f, 0.02f);
    resetKf(g_kf_vib,  0.0005f, 0.0002f, 0.005f);
    resetKf(g_kf_mse,  1e-6f,   5e-7f,   1e-4f);
    g_prev_ms = 0U;
    memset(&g_last_report, 0, sizeof(g_last_report));
    g_last_report.ttf_temp_sec    = NAN;
    g_last_report.ttf_volt_sec    = NAN;
    g_last_report.ttf_vib_sec     = NAN;
    g_last_report.ttf_mse_sec     = NAN;
    g_last_report.ttf_min_sec     = NAN;
    g_last_report.limiting_domain = "none";
}

void aiPrognosticsSetBaselines(float temp_baseline_c, bool active) {
    g_custom_base_temp = active && !isnan(temp_baseline_c) && !isinf(temp_baseline_c);
    if (g_custom_base_temp) {
        g_temp_baseline_c = temp_baseline_c;
    }
}

PrognosisReport aiPrognosticsUpdate(
    const SensorSnapshot& snap,
    float mse,
    float mse_threshold,
    uint32_t now_ms)
{
    float dt_sec = 0.5f;
    if (g_prev_ms != 0U && now_ms > g_prev_ms) {
        dt_sec = static_cast<float>(now_ms - g_prev_ms) * 0.001f;
        if (dt_sec < 0.05f) dt_sec = 0.05f;
        if (dt_sec > 5.0f)  dt_sec = 5.0f;
    }
    g_prev_ms = now_ms;

    if (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) stepKf(g_kf_temp, snap.temperature_c, dt_sec);
    if (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) stepKf(g_kf_volt, snap.voltage_v, dt_sec);
    if (snap.valid_flags & SENSOR_FLAG_VIB_VALID)  stepKf(g_kf_vib,  snap.vibration_g, dt_sec);
    if (!isnan(mse) && !isinf(mse))                stepKf(g_kf_mse,  mse, dt_sec);

    PrognosisReport r{};
    r.valid         = true;
    r.temp_vel_c_s  = g_kf_temp.initialized ? g_kf_temp.v : 0.0f;
    r.volt_vel_v_s  = g_kf_volt.initialized ? g_kf_volt.v : 0.0f;
    r.vib_vel_g_s   = g_kf_vib.initialized  ? g_kf_vib.v  : 0.0f;
    r.mse_vel_per_s = g_kf_mse.initialized  ? g_kf_mse.v  : 0.0f;

    const float temp_limit = g_custom_base_temp
        ? fminf(kLimitTempDefaultC, g_temp_baseline_c + 25.0f)
        : kLimitTempDefaultC;

    r.ttf_temp_sec = g_kf_temp.initialized
        ? computeUpperTtf(g_kf_temp.x, g_kf_temp.v, temp_limit, kMinSlopeTempCS)
        : NAN;
    r.ttf_volt_sec = g_kf_volt.initialized
        ? computeLowerTtf(g_kf_volt.x, g_kf_volt.v, kLimitVoltLowV, kMinSlopeVoltVS)
        : NAN;
    r.ttf_vib_sec = g_kf_vib.initialized
        ? computeUpperTtf(g_kf_vib.x, g_kf_vib.v, kLimitVibHighG, kMinSlopeVibGS)
        : NAN;
    r.ttf_mse_sec = (g_kf_mse.initialized && mse_threshold > 0.0f)
        ? computeUpperTtf(g_kf_mse.x, g_kf_mse.v, mse_threshold, kMinSlopeMseS)
        : NAN;

    r.ttf_min_sec     = NAN;
    r.limiting_domain = "none";

    auto checkHorizon = [&](float t, const char* name) {
        if (!isnan(t) && (isnan(r.ttf_min_sec) || t < r.ttf_min_sec)) {
            r.ttf_min_sec     = t;
            r.limiting_domain = name;
        }
    };
    checkHorizon(r.ttf_temp_sec, "temperature");
    checkHorizon(r.ttf_volt_sec, "voltage");
    checkHorizon(r.ttf_vib_sec,  "vibration");
    checkHorizon(r.ttf_mse_sec,  "mse");

    r.imminent_warning = (!isnan(r.ttf_min_sec) && r.ttf_min_sec > 0.0f && r.ttf_min_sec < 180.0f);
    g_last_report = r;
    return r;
}

const PrognosisReport& aiPrognosticsGetLastReport() {
    return g_last_report;
}
