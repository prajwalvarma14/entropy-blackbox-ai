#ifndef BLE_MANAGER_H
#define BLE_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "blackbox_config.h"
#include "sensor_manager.h"
#include "ai_inference.h"
#include "blackbox_manager.h"

struct BleQuestionRequest {
    int32_t id;
    char message[ASSISTANT_MAX_QUESTION_LEN + 1];
};

struct BleDiagnostics {
    uint32_t rx_dropped_oversize;
    uint32_t rx_dropped_queue_full;
    uint32_t rx_rejected_invalid;
    uint32_t tx_notify_failures;
    uint32_t last_tx_us;
    uint16_t negotiated_mtu;
    bool connected;
    bool subscribed;
    bool advertising;
};

// Lifecycle
bool bleManagerInit();

// Non-blocking service tick: handles disconnect cleanup, re-advertising, and priority TX
void bleManagerUpdate(uint32_t now_ms);

// Returns true when the response TX slot is free to accept a new answer
bool bleManagerCanAcceptResponse();

// Pop and validate the next complete (\n-delimited) question from the FIFO RX queue
bool bleManagerPollQuestion(BleQuestionRequest* out_req);

// Force-clear the lowest-priority pending status frame so a question response
// can be queued immediately.  Safe to call any time from Core 1.
void bleManagerClearPendingStatus();

// Priority 1 (Highest): Queue immediate anomaly alert notification
bool bleManagerQueueAnomalyAlert(float mse, float threshold, uint32_t now_ms);

// Priority 2 (Medium): Queue offline assistant response matched by request ID
bool bleManagerQueueQuestionResponse(int32_t request_id,
                                     const char* answer,
                                     bool valid);

// Priority 3 (Lowest): Queue periodic live sensor & AI status notification
bool bleManagerQueueLiveStatus(const SensorSnapshot& snap,
                               const AiInferenceResult& ai_res,
                               SystemOperatingStatus sys_status);

// Connection, advertising & performance diagnostics (concurrency-safe)
bool bleManagerIsConnected();
bool bleManagerIsSubscribed();
bool bleManagerIsAdvertising();
uint16_t bleManagerGetNegotiatedMtu();
uint32_t bleManagerGetLastTxTimeUs();
BleDiagnostics bleManagerGetDiagnostics();

#endif // BLE_MANAGER_H
