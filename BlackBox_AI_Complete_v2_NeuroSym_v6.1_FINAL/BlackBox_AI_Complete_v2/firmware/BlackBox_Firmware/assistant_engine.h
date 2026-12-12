#ifndef ASSISTANT_ENGINE_H
#define ASSISTANT_ENGINE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "blackbox_config.h"

// ============================================================================
// ASSISTANT ENGINE — Offline NLP Command Parser & Q&A Engine
//
// All commands are matched via deterministic keyword scoring (no heap, no RTOS).
//
// CAR DOMAIN COMMANDS (new):
//   The BlackBox is treated as a car ECU black-box.  Sensor mappings:
//     temperature_c  -> engine/coolant temperature
//     vibration_g    -> engine/wheel vibration
//     accel_mag_g    -> road shock / suspension response
//     voltage_v      -> 12V car battery voltage
//     current_a      -> alternator / electrical load current
// ============================================================================

enum AssistantCommand : uint8_t {
    CMD_UNKNOWN = 0,
    // --- Sensor readings ---
    CMD_GET_TEMPERATURE,
    CMD_GET_VIBRATION,
    CMD_GET_VOLTAGE,
    CMD_GET_CURRENT,
    CMD_GET_POWER,              // power = voltage * current
    CMD_GET_ACCEL_MAG,          // raw acceleration magnitude
    // --- AI classification ---
    CMD_GET_STATUS,
    CMD_GET_AI_STATUS,
    CMD_GET_THRESHOLD,
    CMD_GET_CONFIDENCE,         // anomaly confidence score
    CMD_GET_SEVERITY,           // 0-10 severity score
    CMD_GET_GRADE,              // NORMAL/LOW/MEDIUM/HIGH/CRITICAL
    CMD_GET_TREND,              // STABLE/RISING/FALLING/UNSTABLE
    CMD_GET_FEATURE_ERRORS,     // per-feature sq_err breakdown
    CMD_GET_OUT_OF_RANGE,       // features outside training range
    // --- Anomaly history ---
    CMD_EXPLAIN_LAST_ANOMALY,
    CMD_GET_LAST_ANOMALY,
    CMD_GET_ANOMALY_COUNT,
    CMD_GET_RECENT_EVENTS,
    // --- Sensor health ---
    CMD_GET_SENSOR_HEALTH,
    // --- System info ---
    CMD_GET_UPTIME,
    CMD_GET_BLE_STATUS,
    CMD_GET_MODEL_STATUS,
    CMD_GET_BOOT_COUNT,
    CMD_RUN_DIAGNOSTICS,
    // --- Control ---
    CMD_START_CALIBRATION,
    CMD_ABORT_CALIBRATION,
    CMD_GET_CALIBRATION_STATUS,
    // =========================================================
    // CAR-DOMAIN COMMANDS
    // =========================================================
    CMD_CAR_IS_IT_SAFE_TO_DRIVE,     // "is it safe to drive?" / "can I drive?"
    CMD_CAR_WHAT_IS_WRONG,           // "what is wrong?" / "what's giving error?"
    CMD_CAR_HOW_TO_FIX,              // "how do I fix this?" / "how to repair?"
    CMD_CAR_ENGINE_TEMP,             // "engine temperature" / "is my engine overheating?"
    CMD_CAR_BATTERY,                 // "car battery" / "battery voltage low?"
    CMD_CAR_VIBRATION,               // "why is the car vibrating?" / "rough ride"
    CMD_CAR_ELECTRICAL,              // "electrical problem" / "alternator"
    CMD_CAR_FAULT_HISTORY,           // "show fault history" / "past errors"
    CMD_CAR_URGENCY,                 // "how urgent is this?" / "should I stop now?"
    CMD_CAR_FULL_REPORT,             // "give me a full car report"
    CMD_GET_WATCHDOG_STATUS,         // "watchdog status" / "is AI healthy?"
    CMD_GET_FUSION_STATE,            // "sensor fusion" / "compound fault?"
    // =========================================================
    // CONVERSATIONAL & AI EXPLAINABILITY COMMANDS
    // =========================================================
    CMD_GREETING,                    // "hi", "hello", "good morning"
    CMD_HOW_ARE_YOU,                 // "how are you", "what's up"
    CMD_IDENTITY,                    // "who are you", "what are you"
    CMD_EXPLAIN_AI_CONCEPTS,         // "how does AI work", "what is MSE/CUSUM/TinyOL"
    CMD_THANKS,                      // "thanks", "cool", "got it"
    CMD_GOODBYE,                     // "bye", "goodbye"
    CMD_CAR_GENERAL_CHECK,           // "how is my car?", "is everything ok?"
    CMD_GET_PROGNOSIS,               // "predict", "ttf", "rul", "will it overheat?"
    CMD_GET_CLASSIFIER,              // "classifier", "which fault", "probabilities"
    CMD_GET_MEMORY_INFO,             // "storage", "memory", "flash left", "ram"
    CMD_RUN_BENCHMARK,               // "benchmark", "speed test", "ai latency"
    // =========================================================
    // BLACKBOX-NANOLM (On-Chip NanoEmbed-RAG + NanoGPT-MQA)
    // =========================================================
    CMD_AI_CAPABILITIES,             // "what can you do?", "list features"
    CMD_NANOGPT_CHAT,                // "gpt <prompt>", "nanogpt <prompt>"
    CMD_NANORAG_QUERY,               // "rag <query>", "knowledge <query>"
    CMD_NANOLM_GENERAL,              // Automatic open-domain RAG/GPT response
    CMD_CALCULATOR,                  // Exact arithmetic & unit conversion engine
    CMD_HELP,
    CMD_COUNT
};

struct AssistantResponse {
    AssistantCommand command;
    bool             valid;
    uint32_t         parse_time_us;
    char             answer[ASSISTANT_MAX_ANSWER_LEN];
};

// Parse raw question text into a deterministic command ID
AssistantCommand assistantParseCommand(const char* raw_question);

// End-to-end offline question handler
void assistantHandleQuestion(const char* raw_question,
                              bool ble_connected,
                              bool ble_advertising,
                              AssistantResponse* out_response);

const char* assistantCommandToString(AssistantCommand cmd);
uint32_t    assistantGetLastParseTimeUs();
void        assistantResetContext();

#endif // ASSISTANT_ENGINE_H
