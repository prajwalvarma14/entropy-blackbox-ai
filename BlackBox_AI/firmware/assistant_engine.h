#ifndef ASSISTANT_ENGINE_H
#define ASSISTANT_ENGINE_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "blackbox_config.h"

enum AssistantCommand : uint8_t {
    CMD_UNKNOWN = 0,
    CMD_GET_TEMPERATURE,
    CMD_GET_VIBRATION,
    CMD_GET_VOLTAGE,
    CMD_GET_CURRENT,
    CMD_GET_STATUS,
    CMD_GET_AI_STATUS,
    CMD_GET_THRESHOLD,
    CMD_EXPLAIN_LAST_ANOMALY,
    CMD_GET_LAST_ANOMALY,
    CMD_GET_ANOMALY_COUNT,
    CMD_GET_RECENT_EVENTS,
    CMD_GET_SENSOR_HEALTH,
    CMD_GET_UPTIME,
    CMD_GET_BLE_STATUS,
    CMD_GET_MODEL_STATUS,
    CMD_RUN_DIAGNOSTICS,
    CMD_HELP
};

struct AssistantResponse {
    AssistantCommand command;
    bool valid;
    uint32_t parse_time_us;
    char answer[ASSISTANT_MAX_ANSWER_LEN];
};

// Parse raw question text into a deterministic command ID (fixed buffers)
AssistantCommand assistantParseCommand(const char* raw_question);

// End-to-end offline question handler using live BlackBoxState & verified BLE flags
void assistantHandleQuestion(const char* raw_question,
                             bool ble_connected,
                             bool ble_advertising,
                             AssistantResponse* out_response);

// Command name helper for logging and testing
const char* assistantCommandToString(AssistantCommand cmd);

// Latest measured parse latency (microseconds)
uint32_t assistantGetLastParseTimeUs();

#endif // ASSISTANT_ENGINE_H