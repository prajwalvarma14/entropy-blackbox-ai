#ifndef AI_WATCHDOG_H
#define AI_WATCHDOG_H

#include <stdint.h>
#include <stdbool.h>
#include "blackbox_config.h"

// ============================================================================
// AI WATCHDOG — Inference Health Monitor & Stuck-Model Detector
//
// Monitors the AI inference engine for:
//   - Stuck inference: no new valid results within timeout window
//   - Frozen MSE: MSE is non-NaN but completely static (model output frozen)
//   - Extreme MSE: MSE exceeds a physically impossible ceiling
//   - Init failure: AI never initialized or failed init
//   - Consecutive error accumulation
//
// On fault detection: triggers AI re-init attempt, records fault event,
// provides BLE-reportable health status.
//
// All timing is based on millis() — no RTOS / FreeRTOS dependency.
// ============================================================================

// Watchdog configuration (tune in blackbox_config.h if needed)
#ifndef AI_WDG_STUCK_TIMEOUT_MS
  #define AI_WDG_STUCK_TIMEOUT_MS       5000UL   // 5 s without valid inference = stuck
#endif
#ifndef AI_WDG_FROZEN_MSE_TOLERANCE
  #define AI_WDG_FROZEN_MSE_TOLERANCE   1e-9f    // MSE change below this = frozen
#endif
#ifndef AI_WDG_FROZEN_COUNT_THRESHOLD
  #define AI_WDG_FROZEN_COUNT_THRESHOLD 10U      // 10 identical MSE values in a row
#endif
#ifndef AI_WDG_MAX_SANE_MSE
  #define AI_WDG_MAX_SANE_MSE           100.0f   // MSE above this is physically impossible
#endif
#ifndef AI_WDG_MAX_CONSECUTIVE_ERRORS
  #define AI_WDG_MAX_CONSECUTIVE_ERRORS 5U       // trigger recovery after N consecutive errors
#endif
#ifndef AI_WDG_REINIT_COOLDOWN_MS
  #define AI_WDG_REINIT_COOLDOWN_MS     10000UL  // min 10 s between re-init attempts
#endif

enum AiWatchdogFault : uint8_t {
    AI_WDG_OK               = 0,
    AI_WDG_FAULT_STUCK,          // No inference within timeout
    AI_WDG_FAULT_FROZEN_MSE,     // MSE output is frozen (stuck model weights / quantization)
    AI_WDG_FAULT_INSANE_MSE,     // MSE exceeds physical ceiling
    AI_WDG_FAULT_NEVER_INIT,     // AI engine never successfully initialized
    AI_WDG_FAULT_CONSECUTIVE_ERR // Too many consecutive AI_CLASS_ERROR results
};

struct AiWatchdogStatus {
    AiWatchdogFault fault;
    bool            healthy;             // True when no active fault
    uint32_t        last_valid_ms;       // Uptime of last successful inference
    uint32_t        consecutive_errors;  // Current error streak
    uint32_t        frozen_mse_count;    // Current frozen MSE streak
    uint32_t        total_reinit_count;  // Lifetime re-init attempts
    uint32_t        total_fault_count;   // Lifetime faults detected
    float           last_mse;            // Last seen MSE value
    bool            reinit_attempted;    // Was re-init attempted this fault episode?
};

// ============================================================================
// LIFECYCLE
// ============================================================================

void aiWatchdogInit();

// Feed each inference result into the watchdog — call every AI cycle
// Returns true if the watchdog detected a new fault this cycle
bool aiWatchdogFeed(bool result_valid, float mse, uint32_t now_ms);

// Explicit reset (call after successful recovery or boot)
void aiWatchdogReset();

// ============================================================================
// QUERIES
// ============================================================================

const AiWatchdogStatus& aiWatchdogGetStatus();
bool aiWatchdogIsHealthy();
const char* aiWatchdogFaultToString(AiWatchdogFault f);

#endif // AI_WATCHDOG_H
