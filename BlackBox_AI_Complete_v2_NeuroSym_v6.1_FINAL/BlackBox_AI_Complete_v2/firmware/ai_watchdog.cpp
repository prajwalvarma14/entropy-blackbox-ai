#include "ai_watchdog.h"

#include <Arduino.h>
#include <math.h>
#include <string.h>

#include "ai_inference.h"
#include "blackbox_config.h"

namespace {

AiWatchdogStatus g_status = {};
bool             g_initialized = false;

} // namespace

void aiWatchdogInit() {
    memset(&g_status, 0, sizeof(g_status));
    g_status.fault              = AI_WDG_OK;
    g_status.healthy            = true;
    g_status.last_valid_ms      = millis();
    g_status.consecutive_errors = 0;
    g_status.frozen_mse_count   = 0;
    g_status.total_reinit_count = 0;
    g_status.total_fault_count  = 0;
    g_status.last_mse           = NAN;
    g_status.reinit_attempted   = false;
    g_initialized               = true;
    BB_LOGLN("[WDG] AI watchdog initialized.");
}

bool aiWatchdogFeed(bool result_valid, float mse, uint32_t now_ms) {
    if (!g_initialized) {
        aiWatchdogInit();
    }

    const AiModelInfo& model = aiInferenceGetModelInfo();
    bool fault_detected = false;

    // --- 1. Init failure check ---
    if (!model.initialized) {
        if (g_status.fault != AI_WDG_FAULT_NEVER_INIT) {
            g_status.fault        = AI_WDG_FAULT_NEVER_INIT;
            g_status.healthy      = false;
            g_status.total_fault_count++;
            fault_detected        = true;
            BB_LOGLN("[WDG] FAULT: AI model never initialized.");
        }
        // Try re-init if cooldown has elapsed
        static uint32_t s_last_never_init_retry_ms = 0;
        if (!g_status.reinit_attempted ||
            static_cast<uint32_t>(now_ms - s_last_never_init_retry_ms) > AI_WDG_REINIT_COOLDOWN_MS) {
            BB_LOGLN("[WDG] Attempting AI re-init...");
            g_status.reinit_attempted = true;
            s_last_never_init_retry_ms = now_ms;
            g_status.total_reinit_count++;
            if (aiInferenceInit()) {
                BB_LOGLN("[WDG] AI re-init SUCCESS.");
                aiWatchdogReset();
                return false;
            } else {
                BB_LOGF("[WDG] AI re-init FAILED (%s).\n",
                        aiInitErrorToString(model.init_error));
            }
        }
        return fault_detected;
    }

    // --- 2. Valid result tracking ---
    if (result_valid && !isnan(mse) && !isinf(mse)) {
        g_status.last_valid_ms      = now_ms;
        g_status.consecutive_errors = 0;

        // --- 2a. Frozen MSE detection ---
        if (!isnan(g_status.last_mse)) {
            const float delta = fabsf(mse - g_status.last_mse);
            if (delta < AI_WDG_FROZEN_MSE_TOLERANCE) {
                g_status.frozen_mse_count++;
                if (g_status.frozen_mse_count >= AI_WDG_FROZEN_COUNT_THRESHOLD) {
                    if (g_status.fault != AI_WDG_FAULT_FROZEN_MSE) {
                        g_status.fault   = AI_WDG_FAULT_FROZEN_MSE;
                        g_status.healthy = false;
                        g_status.total_fault_count++;
                        fault_detected   = true;
                        BB_LOGF("[WDG] FAULT: MSE frozen at %.8f for %u cycles.\n",
                                mse, static_cast<unsigned int>(g_status.frozen_mse_count));
                    }
                }
            } else {
                // MSE is changing — reset frozen counter
                g_status.frozen_mse_count = 0;
                if (g_status.fault == AI_WDG_FAULT_FROZEN_MSE) {
                    BB_LOGLN("[WDG] Frozen MSE resolved.");
                    g_status.fault   = AI_WDG_OK;
                    g_status.healthy = true;
                }
            }
        }
        g_status.last_mse = mse;

        // --- 2b. Insane MSE ceiling ---
        if (mse > AI_WDG_MAX_SANE_MSE) {
            if (g_status.fault != AI_WDG_FAULT_INSANE_MSE) {
                g_status.fault   = AI_WDG_FAULT_INSANE_MSE;
                g_status.healthy = false;
                g_status.total_fault_count++;
                fault_detected   = true;
                BB_LOGF("[WDG] FAULT: MSE=%.4f exceeds physical ceiling %.1f.\n",
                        mse, AI_WDG_MAX_SANE_MSE);
            }
        } else if (g_status.fault == AI_WDG_FAULT_INSANE_MSE) {
            BB_LOGLN("[WDG] Insane MSE resolved.");
            g_status.fault   = AI_WDG_OK;
            g_status.healthy = true;
        }

    } else {
        // --- 3. Invalid or error result ---
        g_status.consecutive_errors++;

        if (g_status.consecutive_errors >= AI_WDG_MAX_CONSECUTIVE_ERRORS) {
            if (g_status.fault != AI_WDG_FAULT_CONSECUTIVE_ERR) {
                g_status.fault   = AI_WDG_FAULT_CONSECUTIVE_ERR;
                g_status.healthy = false;
                g_status.total_fault_count++;
                fault_detected   = true;
                BB_LOGF("[WDG] FAULT: %u consecutive AI errors.\n",
                        static_cast<unsigned int>(g_status.consecutive_errors));
            }
        }
    }

    // --- 4. Stuck inference timeout ---
    const uint32_t idle_ms = static_cast<uint32_t>(now_ms - g_status.last_valid_ms);
    if (idle_ms > AI_WDG_STUCK_TIMEOUT_MS) {
        if (g_status.fault != AI_WDG_FAULT_STUCK) {
            g_status.fault   = AI_WDG_FAULT_STUCK;
            g_status.healthy = false;
            g_status.total_fault_count++;
            fault_detected   = true;
            BB_LOGF("[WDG] FAULT: No valid inference for %lu ms (stuck).\n",
                    static_cast<unsigned long>(idle_ms));
        }

        // Attempt recovery
        if (!g_status.reinit_attempted ||
            idle_ms > AI_WDG_REINIT_COOLDOWN_MS) {
            g_status.reinit_attempted = true;
            g_status.total_reinit_count++;
            BB_LOGLN("[WDG] Attempting AI re-init (stuck recovery)...");
            if (aiInferenceInit()) {
                BB_LOGLN("[WDG] Re-init SUCCESS — watchdog reset.");
                aiWatchdogReset();
                return false;
            } else {
                BB_LOGF("[WDG] Re-init FAILED: %s\n",
                        aiInitErrorToString(model.init_error));
            }
        }
    } else if (g_status.fault == AI_WDG_FAULT_STUCK) {
        // Recovered from stuck state without re-init
        BB_LOGLN("[WDG] Stuck state resolved — inference resumed.");
        g_status.fault            = AI_WDG_OK;
        g_status.healthy          = true;
        g_status.reinit_attempted = false;
    }

    return fault_detected;
}

void aiWatchdogReset() {
    g_status.fault              = AI_WDG_OK;
    g_status.healthy            = true;
    g_status.last_valid_ms      = millis();
    g_status.consecutive_errors = 0;
    g_status.frozen_mse_count   = 0;
    g_status.last_mse           = NAN;
    g_status.reinit_attempted   = false;
    BB_LOGLN("[WDG] Watchdog reset to healthy state.");
}

const AiWatchdogStatus& aiWatchdogGetStatus() {
    return g_status;
}

bool aiWatchdogIsHealthy() {
    return g_status.healthy;
}

const char* aiWatchdogFaultToString(AiWatchdogFault f) {
    switch (f) {
        case AI_WDG_OK:                    return "OK";
        case AI_WDG_FAULT_STUCK:           return "STUCK";
        case AI_WDG_FAULT_FROZEN_MSE:      return "FROZEN_MSE";
        case AI_WDG_FAULT_INSANE_MSE:      return "INSANE_MSE";
        case AI_WDG_FAULT_NEVER_INIT:      return "NEVER_INIT";
        case AI_WDG_FAULT_CONSECUTIVE_ERR: return "CONSECUTIVE_ERR";
        default:                           return "UNKNOWN";
    }
}
