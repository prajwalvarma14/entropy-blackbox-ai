#include "ble_manager.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ai_confidence.h"
#include "ai_trend.h"
#include "ai_inference.h"

static_assert(BLE_RX_BUFFER_SIZE >= (ASSISTANT_MAX_QUESTION_LEN + 32),
              "BLE_RX_BUFFER_SIZE must fit JSON envelope plus max question");
static_assert(BLE_TX_BUFFER_SIZE >= 128,
              "BLE_TX_BUFFER_SIZE too small for JSON response envelope");

namespace {

constexpr uint32_t kTxChunkIntervalMs = 15UL;
constexpr uint8_t  kBleRxQueueDepth   = 4U;
constexpr uint8_t  kBlePlainTxDepth   = 4U;
constexpr size_t   kMaxAttWriteBytes  = 512U;

NimBLEServer*         g_server  = nullptr;
NimBLECharacteristic* g_tx_char = nullptr;
NimBLECharacteristic* g_rx_char = nullptr;

// Spinlock guarding all state shared between NimBLE task (Core 0) and loop() (Core 1)
portMUX_TYPE g_ble_mux = portMUX_INITIALIZER_UNLOCKED;

bool     g_connected        = false;
bool     g_subscribed       = false;
bool     g_restart_adv_flag = false;
uint16_t g_negotiated_mtu   = 23;

// Fixed-size RX fragment assembler + 4-slot FIFO queue (application static memory)
char     g_rx_asm[BLE_RX_BUFFER_SIZE];
size_t   g_rx_asm_len    = 0;
bool     g_rx_overflowed = false;

char     g_rx_queue[kBleRxQueueDepth][BLE_RX_BUFFER_SIZE];
uint8_t  g_rx_q_head  = 0;
uint8_t  g_rx_q_tail  = 0;
uint8_t  g_rx_q_count = 0;

uint32_t g_rx_dropped_oversize   = 0;
uint32_t g_rx_dropped_queue_full = 0;
uint32_t g_rx_rejected_invalid   = 0; // Core 1 only
uint32_t g_tx_notify_failures    = 0; // Core 1 only

// Three dedicated static priority TX slots (Core 1 only)
char g_alert_buf[220];   // enlarged for enriched alert payload (grade+score+primary)
bool g_alert_pending = false;

char g_resp_buf[BLE_TX_BUFFER_SIZE];
bool g_resp_pending = false;

char    g_plain_q[kBlePlainTxDepth][BLE_TX_BUFFER_SIZE];
uint8_t g_plain_head  = 0;
uint8_t g_plain_tail  = 0;
uint8_t g_plain_count = 0;

char g_status_buf[BLE_TX_BUFFER_SIZE];  // enlarged for 5-feature + AI fields
bool g_status_pending = false;

// Active non-blocking TX chunking state (Core 1 only)
char     g_active_tx[BLE_TX_BUFFER_SIZE];
size_t   g_active_tx_len    = 0;
size_t   g_active_tx_offset = 0;
uint32_t g_last_chunk_ms    = 0;

uint32_t g_last_alert_ms = 0;
uint32_t g_last_tx_us    = 0;

// Clear all pending TX frames and reset alert cooldown on disconnect
void clearPendingTxState() {
    g_active_tx_len    = 0;
    g_active_tx_offset = 0;
    g_alert_pending    = false;
    g_resp_pending     = false;
    g_plain_head       = 0;
    g_plain_tail       = 0;
    g_plain_count      = 0;
    g_status_pending   = false;
    g_last_alert_ms    = 0; // Allow new anomaly alerts immediately after reconnect
}

const char* bleStatusString(SystemOperatingStatus status) {
    switch (status) {
        case SYS_STATUS_NORMAL:
        case SYS_STATUS_DEGRADED:        return "NORMAL";
        case SYS_STATUS_ANOMALY_PENDING: return "ANOMALY PENDING";
        case SYS_STATUS_ANOMALY:
        case SYS_STATUS_ANOMALY_RISING:  return "ANOMALY";
        case SYS_STATUS_SENSOR_FAULT:    return "SENSOR FAULT";
        case SYS_STATUS_AI_FAULT:        return "AI FAULT";
        default:                         return blackboxSystemStatusToString(status);
    }
}

// Escape string safely into dst (capacity dst_size incl. NUL) without splitting escapes
void escapeJsonStringBounded(const char* src, char* dst, size_t dst_size) {
    if (!dst || dst_size == 0) {
        return;
    }
    size_t pos = 0;
    if (src) {
        for (size_t i = 0; src[i] != '\0'; ++i) {
            const char c = src[i];
            if (c == '"' || c == '\\') {
                if (pos + 2 >= dst_size) {
                    break;
                }
                dst[pos++] = '\\';
                dst[pos++] = c;
            } else if (c == '\n' || c == '\r' || c == '\t') {
                if (pos + 1 >= dst_size) {
                    break;
                }
                dst[pos++] = ' ';
            } else if (static_cast<unsigned char>(c) >= 0x20) {
                if (pos + 1 >= dst_size) {
                    break;
                }
                dst[pos++] = c;
            }
        }
    }
    dst[pos] = '\0';
}

const char* skipWs(const char* p) {
    while (p && *p && isspace(static_cast<unsigned char>(*p))) {
        ++p;
    }
    return p;
}

// Parse a JSON quoted string starting at opening '"'.
// Returns pointer immediately after closing '"', or nullptr if malformed/unterminated/oversized.
const char* parseJsonQuotedString(const char* p, char* out, size_t out_size) {
    if (!p || *p != '"') {
        return nullptr;
    }
    ++p;

    size_t pos = 0;
    while (*p != '\0') {
        if (*p == '"') {
            if (out && out_size > 0) {
                out[pos] = '\0';
            }
            return p + 1;
        }
        char ch = *p++;
        if (ch == '\\') {
            if (*p == '\0') {
                return nullptr;
            }
            const char esc = *p++;
            switch (esc) {
                case '"':  ch = '"';  break;
                case '\\': ch = '\\'; break;
                case '/':  ch = '/';  break;
                case 'n':
                case 'r':
                case 't':  ch = ' ';  break;
                default:   return nullptr;
            }
        } else if (static_cast<unsigned char>(ch) < 0x20) {
            return nullptr;
        }

        if (out && out_size > 0) {
            if (pos + 1 >= out_size) {
                return nullptr;
            }
            out[pos++] = ch;
        }
    }
    return nullptr;
}

// Strict flat JSON parser for:
//   {"type":"question","id":1,"message":"What is the temperature?"}
// Rejects duplicate "type"/"id"/"message" keys, invalid types, malformed syntax, and trailing data.
bool parseJsonQuestion(const char* raw, BleQuestionRequest* out_req) {
    if (!raw || !out_req) {
        return false;
    }

    const char* p = skipWs(raw);
    if (*p != '{') {
        return false;
    }
    ++p;

    bool has_type    = false;
    bool type_valid  = false;
    bool has_id      = false;
    bool has_message = false;
    int32_t parsed_id = 0;
    char parsed_msg[ASSISTANT_MAX_QUESTION_LEN + 1];
    parsed_msg[0] = '\0';

    p = skipWs(p);
    if (*p == '}') {
        return false;
    }

    while (*p != '\0') {
        p = skipWs(p);
        char key[24];
        p = parseJsonQuotedString(p, key, sizeof(key));
        if (!p) {
            return false;
        }

        p = skipWs(p);
        if (*p != ':') {
            return false;
        }
        ++p;
        p = skipWs(p);

        if (strcmp(key, "type") == 0) {
            if (has_type) {
                return false; // Reject duplicate "type" key
            }
            char val[24];
            p = parseJsonQuotedString(p, val, sizeof(val));
            if (!p) {
                return false;
            }
            has_type   = true;
            type_valid = (strcmp(val, "question") == 0);
        } else if (strcmp(key, "id") == 0) {
            if (has_id) {
                return false; // Reject duplicate "id" key
            }
            char* endptr = nullptr;
            const long v = strtol(p, &endptr, 10);
            if (endptr == p || v < INT32_MIN || v > INT32_MAX) {
                return false;
            }
            has_id    = true;
            parsed_id = static_cast<int32_t>(v);
            p = endptr;
        } else if (strcmp(key, "message") == 0) {
            if (has_message) {
                return false; // Reject duplicate "message" key
            }
            p = parseJsonQuotedString(p, parsed_msg, sizeof(parsed_msg));
            if (!p || parsed_msg[0] == '\0') {
                return false;
            }
            has_message = true;
        } else {
            if (*p == '"') {
                p = parseJsonQuotedString(p, nullptr, 0);
                if (!p) {
                    return false;
                }
            } else if (*p == '-' || isdigit(static_cast<unsigned char>(*p))) {
                char* endptr = nullptr;
                (void)strtod(p, &endptr);
                if (endptr == p) {
                    return false;
                }
                p = endptr;
            } else if (strncmp(p, "true", 4) == 0) {
                p += 4;
            } else if (strncmp(p, "false", 5) == 0) {
                p += 5;
            } else if (strncmp(p, "null", 4) == 0) {
                p += 4;
            } else {
                return false;
            }
        }

        p = skipWs(p);
        if (*p == ',') {
            ++p;
            continue;
        }
        if (*p == '}') {
            ++p;
            p = skipWs(p);
            if (*p != '\0') {
                return false;
            }
            break;
        }
        return false;
    }

    if (!has_type || !type_valid || !has_message) {
        return false;
    }

    out_req->id = parsed_id;
    strncpy(out_req->message, parsed_msg, ASSISTANT_MAX_QUESTION_LEN);
    out_req->message[ASSISTANT_MAX_QUESTION_LEN] = '\0';
    return true;
}

void formatJsonFloatOrNull(float val, bool valid, int decimals, char* buf, size_t len) {
    if (!valid || isnan(val) || isinf(val)) {
        snprintf(buf, len, "null");
    } else {
        snprintf(buf, len, "%.*f", decimals, val);
    }
}

// NimBLE-Arduino 2.6.0+ Server Callbacks (short, non-blocking)
class BlackBoxServerCallbacks : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) override {
        (void)pServer;
        const uint16_t mtu = connInfo.getMTU();
        portENTER_CRITICAL(&g_ble_mux);
        g_connected      = true;
        g_negotiated_mtu = mtu;
        portEXIT_CRITICAL(&g_ble_mux);
    }

    void onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) override {
        (void)pServer;
        (void)connInfo;
        (void)reason;
        // Clear RX assembly buffer AND all queued RX requests atomically on disconnect
        portENTER_CRITICAL(&g_ble_mux);
        g_rx_asm_len       = 0;
        g_rx_overflowed    = false;
        g_rx_q_head        = 0;
        g_rx_q_tail        = 0;
        g_rx_q_count       = 0;
        g_connected        = false;
        g_subscribed       = false;
        g_negotiated_mtu   = 23;
        g_restart_adv_flag = true;
        portEXIT_CRITICAL(&g_ble_mux);
    }

    void onMTUChange(uint16_t MTU, NimBLEConnInfo& connInfo) override {
        (void)connInfo;
        portENTER_CRITICAL(&g_ble_mux);
        g_negotiated_mtu = MTU;
        portEXIT_CRITICAL(&g_ble_mux);
    }
};

// NimBLE-Arduino 2.6.0+ Characteristic Callbacks (short, bounded, fixed app buffers)
class BlackBoxCharCallbacks : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
        (void)connInfo;
        // Note: NimBLECharacteristic::getValue() returns NimBLEAttValue by value
        // (managed internally by NimBLE-Arduino); avoids extra std::string copy.
        const NimBLEAttValue val = pCharacteristic->getValue();
        const uint8_t* data = val.data();
        size_t len = val.size();
        if (!data || len == 0) {
            return;
        }
        if (len > kMaxAttWriteBytes) {
            len = kMaxAttWriteBytes;
        }

        portENTER_CRITICAL(&g_ble_mux);
        for (size_t i = 0; i < len; ++i) {
            const char ch = static_cast<char>(data[i]);
            if (ch == '\r') {
                continue;
            }
            if (ch == '\n') {
                if (g_rx_overflowed) {
                    // Discard entire oversized message safely
                    g_rx_asm_len    = 0;
                    g_rx_overflowed = false;
                    g_rx_dropped_oversize++;
                } else if (g_rx_asm_len > 0) {
                    if (g_rx_q_count < kBleRxQueueDepth) {
                        memcpy(g_rx_queue[g_rx_q_tail], g_rx_asm, g_rx_asm_len);
                        g_rx_queue[g_rx_q_tail][g_rx_asm_len] = '\0';
                        g_rx_q_tail = static_cast<uint8_t>((g_rx_q_tail + 1U) % kBleRxQueueDepth);
                        g_rx_q_count++;
                    } else {
                        // Never overwrite unprocessed queued requests
                        g_rx_dropped_queue_full++;
                    }
                    g_rx_asm_len = 0;
                }
            } else if (!g_rx_overflowed) {
                if (g_rx_asm_len < (BLE_RX_BUFFER_SIZE - 1U)) {
                    g_rx_asm[g_rx_asm_len++] = ch;
                } else {
                    g_rx_overflowed = true;
                    g_rx_asm_len    = 0;
                }
            }
        }
        portEXIT_CRITICAL(&g_ble_mux);
    }

    void onSubscribe(NimBLECharacteristic* pCharacteristic,
                     NimBLEConnInfo& connInfo,
                     uint16_t subValue) override {
        (void)pCharacteristic;
        (void)connInfo;
        portENTER_CRITICAL(&g_ble_mux);
        g_subscribed = (subValue != 0);
        portEXIT_CRITICAL(&g_ble_mux);
    }
};

BlackBoxServerCallbacks g_server_callbacks;
BlackBoxCharCallbacks   g_char_callbacks;

void loadNextPriorityTx() {
    // Complete any in-flight multi-chunk frame before switching messages
    if (g_active_tx_offset < g_active_tx_len) {
        return;
    }

    // Strict priority order: 1. Anomaly Alert -> 2. Question Response -> 2b. Plain Text -> 3. Live Status
    if (g_alert_pending) {
        g_active_tx_len = strnlen(g_alert_buf, sizeof(g_alert_buf));
        memcpy(g_active_tx, g_alert_buf, g_active_tx_len);
        g_active_tx_offset = 0;
        g_alert_pending    = false;
    } else if (g_resp_pending) {
        g_active_tx_len = strnlen(g_resp_buf, sizeof(g_resp_buf));
        memcpy(g_active_tx, g_resp_buf, g_active_tx_len);
        g_active_tx_offset = 0;
        g_resp_pending     = false;
    } else if (g_plain_count > 0) {
        g_active_tx_len = strnlen(g_plain_q[g_plain_head], BLE_TX_BUFFER_SIZE);
        memcpy(g_active_tx, g_plain_q[g_plain_head], g_active_tx_len);
        g_active_tx_offset = 0;
        g_plain_head = static_cast<uint8_t>((g_plain_head + 1U) % kBlePlainTxDepth);
        g_plain_count--;
    } else if (g_status_pending) {
        g_active_tx_len = strnlen(g_status_buf, sizeof(g_status_buf));
        memcpy(g_active_tx, g_status_buf, g_active_tx_len);
        g_active_tx_offset = 0;
        g_status_pending   = false;
    }
}

} // namespace

bool bleManagerInit() {
    portENTER_CRITICAL(&g_ble_mux);
    g_connected             = false;
    g_subscribed            = false;
    g_restart_adv_flag      = false;
    g_negotiated_mtu        = 23;
    g_rx_asm_len            = 0;
    g_rx_overflowed         = false;
    g_rx_q_head             = 0;
    g_rx_q_tail             = 0;
    g_rx_q_count            = 0;
    g_rx_dropped_oversize   = 0;
    g_rx_dropped_queue_full = 0;
    portEXIT_CRITICAL(&g_ble_mux);

    g_rx_rejected_invalid = 0;
    g_tx_notify_failures  = 0;
    clearPendingTxState();
    g_last_tx_us = 0;

    NimBLEDevice::init(BLE_DEVICE_NAME);
    NimBLEDevice::setMTU(BLE_PREFERRED_MTU);

    g_server = NimBLEDevice::createServer();
    if (!g_server) {
        BB_LOGLN("[BLE] ERROR: Failed to create NimBLE server.");
        return false;
    }
    g_server->setCallbacks(&g_server_callbacks);

    NimBLEService* service = g_server->createService(BLE_SERVICE_UUID);
    if (!service) {
        BB_LOGLN("[BLE] ERROR: Failed to create BLE service.");
        return false;
    }

    g_tx_char = service->createCharacteristic(
        BLE_CHAR_TX_UUID,
        NIMBLE_PROPERTY::NOTIFY
    );
    g_rx_char = service->createCharacteristic(
        BLE_CHAR_RX_UUID,
        NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR
    );

    if (!g_tx_char || !g_rx_char) {
        BB_LOGLN("[BLE] ERROR: Failed to create RX/TX characteristics.");
        return false;
    }

    g_tx_char->setCallbacks(&g_char_callbacks);
    g_rx_char->setCallbacks(&g_char_callbacks);

    service->start();

    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    if (!adv) {
        BB_LOGLN("[BLE] ERROR: Failed to obtain advertising instance.");
        return false;
    }
    adv->addServiceUUID(BLE_SERVICE_UUID);
    adv->enableScanResponse(true);
    adv->setName(BLE_DEVICE_NAME);
    if (!adv->start()) {
        BB_LOGLN("[BLE] ERROR: Failed to start BLE advertising.");
        return false;
    }

    BB_LOGF("[BLE] Advertising as '%s' (MTU pref=%d, newline-delimited RX).\n",
            BLE_DEVICE_NAME, BLE_PREFERRED_MTU);
    return true;
}

void bleManagerUpdate(uint32_t now_ms) {
    bool restart_adv = false;
    bool connected   = false;
    bool subscribed  = false;
    uint16_t mtu     = 23;

    portENTER_CRITICAL(&g_ble_mux);
    restart_adv = g_restart_adv_flag;
    if (restart_adv) {
        g_restart_adv_flag = false;
    }
    connected  = g_connected;
    subscribed = g_subscribed;
    mtu        = g_negotiated_mtu;
    portEXIT_CRITICAL(&g_ble_mux);

    // Explicit disconnect policy: clear all stale TX alerts/responses/status and resume advertising
    if (restart_adv) {
        clearPendingTxState();
        NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
        if (adv && adv->start()) {
            BB_LOGLN("[BLE] Disconnected; stale RX/TX cleared and advertising resumed.");
        } else {
            BB_LOGLN("[BLE] Disconnected; stale RX/TX cleared (WARNING: advertising restart failed).");
        }
        return;
    }

    if (!connected || !g_tx_char) {
        clearPendingTxState();
        return;
    }

    if (!subscribed) {
        return;
    }

    loadNextPriorityTx();

    if (g_active_tx_offset < g_active_tx_len) {
        if (static_cast<uint32_t>(now_ms - g_last_chunk_ms) >= kTxChunkIntervalMs) {
            const size_t max_payload = (mtu > 23) ? static_cast<size_t>(mtu - 3) : 20U;
            const size_t remaining   = g_active_tx_len - g_active_tx_offset;
            const size_t chunk_len   = (remaining < max_payload) ? remaining : max_payload;

            const uint32_t t0_us = micros();
            g_tx_char->setValue(
                reinterpret_cast<const uint8_t*>(g_active_tx + g_active_tx_offset),
                chunk_len
            );
            const bool sent = g_tx_char->notify();
            g_last_tx_us = static_cast<uint32_t>(micros() - t0_us);

            if (sent) {
                g_active_tx_offset += chunk_len;
            } else {
                // Keep offset unchanged to retry on next tick, or drop frame after repeated failures
                g_tx_notify_failures++;
                g_active_tx_offset = g_active_tx_len;
            }
            g_last_chunk_ms = now_ms;
        }
    }
}

bool bleManagerCanAcceptResponse() {
    return !g_resp_pending;
}

bool bleManagerCanAcceptPlainText() {
    return g_plain_count < kBlePlainTxDepth;
}

bool bleManagerPollQuestion(BleQuestionRequest* out_req) {
    if (!out_req) {
        return false;
    }

    char local_rx[BLE_RX_BUFFER_SIZE];
    bool has_item = false;

    portENTER_CRITICAL(&g_ble_mux);
    if (g_connected && g_rx_q_count > 0) {
        memcpy(local_rx, g_rx_queue[g_rx_q_head], BLE_RX_BUFFER_SIZE);
        g_rx_q_head = static_cast<uint8_t>((g_rx_q_head + 1U) % kBleRxQueueDepth);
        g_rx_q_count--;
        has_item = true;
    }
    portEXIT_CRITICAL(&g_ble_mux);

    if (!has_item) {
        return false;
    }

    memset(out_req, 0, sizeof(BleQuestionRequest));
    const char* trimmed = skipWs(local_rx);
    if (*trimmed == '\0') {
        g_rx_rejected_invalid++;
        return false;
    }

    if (*trimmed == '{') {
        if (!parseJsonQuestion(trimmed, out_req)) {
            g_rx_rejected_invalid++;
            BB_LOGLN("[BLE] Rejected malformed or invalid JSON request.");
            return false;
        }
        out_req->is_json = true;
        return true;
    }

    // Plain-text command/question (trim trailing whitespace, must fit question limit)
    size_t msg_len = strlen(trimmed);
    while (msg_len > 0 && isspace(static_cast<unsigned char>(trimmed[msg_len - 1U]))) {
        msg_len--;
    }
    if (msg_len == 0 || msg_len > ASSISTANT_MAX_QUESTION_LEN) {
        g_rx_rejected_invalid++;
        BB_LOGLN("[BLE] Rejected oversized or empty plain-text request.");
        return false;
    }

    out_req->id      = 0;
    out_req->is_json = false;
    memcpy(out_req->message, trimmed, msg_len);
    out_req->message[msg_len] = '\0';
    return true;
}

bool bleManagerQueueAnomalyAlert(float mse, float threshold, uint32_t now_ms) {
    if (!bleManagerIsConnected() || !bleManagerIsSubscribed()) {
        return false;
    }
    if (g_last_alert_ms != 0 &&
        static_cast<uint32_t>(now_ms - g_last_alert_ms) < BLE_ALERT_COOLDOWN_MS) {
        return false;
    }

    // Enrich alert with ratio, grade, and uptime
    const float   ratio     = (threshold > 0.0f) ? (mse / threshold) : 0.0f;
    const AiInferenceResult& last_ai = aiInferenceGetLastResult();
    const char*   grade_str = aiGradeToString(last_ai.grade);
    const uint32_t uptime_ms = static_cast<uint32_t>(millis());

    const int n = snprintf(
        g_alert_buf, sizeof(g_alert_buf),
        "{\"type\":\"alert\",\"mse\":%.6f,\"threshold\":%.6f,"
        "\"mse_ratio\":%.2f,\"grade\":\"%s\","
        "\"score\":%.1f,\"primary\":\"%s\","
        "\"status\":\"ANOMALY\",\"uptime_ms\":%lu}\n",
        mse, threshold,
        ratio, grade_str,
        last_ai.severity_score,
        aiFeatureIndexToName(last_ai.primary_error_feature),
        static_cast<unsigned long>(uptime_ms)
    );
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(g_alert_buf)) {
        return false;
    }

    g_alert_pending = true;
    g_last_alert_ms = now_ms;
    return true;
}

bool bleManagerQueueQuestionResponse(int32_t request_id,
                                     const char* answer,
                                     bool valid) {
    if (!bleManagerIsConnected() || !bleManagerIsSubscribed() || !answer || g_resp_pending) {
        return false;
    }

    char prefix[64];
    char suffix[32];

    const int p_len = snprintf(
        prefix, sizeof(prefix),
        "{\"type\":\"response\",\"id\":%ld,\"answer\":\"",
        static_cast<long>(request_id)
    );
    const int s_len = snprintf(
        suffix, sizeof(suffix),
        "\",\"valid\":%s}\n",
        valid ? "true" : "false"
    );

    if (p_len <= 0 || s_len <= 0) {
        return false;
    }

    const size_t envelope_len = static_cast<size_t>(p_len) + static_cast<size_t>(s_len);
    if (envelope_len + 2U >= sizeof(g_resp_buf)) {
        return false;
    }

    const size_t max_escaped_cap = sizeof(g_resp_buf) - envelope_len;
    char escaped[BLE_TX_BUFFER_SIZE];
    escapeJsonStringBounded(answer, escaped, max_escaped_cap);

    const int total = snprintf(
        g_resp_buf, sizeof(g_resp_buf),
        "%s%s%s",
        prefix, escaped, suffix
    );
    if (total <= 0 || static_cast<size_t>(total) >= sizeof(g_resp_buf)) {
        return false;
    }

    g_resp_pending = true;
    return true;
}

bool bleManagerQueuePlainText(const char* text) {
    if (!bleManagerIsConnected() || !bleManagerIsSubscribed() || !text ||
        g_plain_count >= kBlePlainTxDepth) {
        return false;
    }

    char* slot = g_plain_q[g_plain_tail];
    size_t len = strnlen(text, BLE_TX_BUFFER_SIZE - 2U);
    if (len == 0) {
        return false;
    }
    memcpy(slot, text, len);
    // Ensure newline terminator required by Entropy BLE framing
    if (slot[len - 1U] != '\n') {
        slot[len++] = '\n';
    }
    slot[len] = '\0';

    g_plain_tail = static_cast<uint8_t>((g_plain_tail + 1U) % kBlePlainTxDepth);
    g_plain_count++;
    return true;
}

bool bleManagerQueueCalibrationStatus(bool active,
                                      uint16_t sample,
                                      uint16_t total,
                                      float threshold) {
    char buf[160];
    const int n = snprintf(
        buf, sizeof(buf),
        "{\"type\":\"calibration\",\"active\":%s,\"sample\":%u,\"total\":%u,\"threshold\":%.6f}\n",
        active ? "true" : "false",
        static_cast<unsigned int>(sample),
        static_cast<unsigned int>(total),
        threshold
    );
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(buf)) {
        return false;
    }
    return bleManagerQueuePlainText(buf);
}

bool bleManagerQueueLiveStatus(const SensorSnapshot& snap,
                               const AiInferenceResult& ai_res,
                               SystemOperatingStatus sys_status) {
    if (!bleManagerIsConnected() || !bleManagerIsSubscribed()) {
        return false;
    }

    // All 5 features + AI grade + confidence + mse_ratio in one enriched status packet
    char t_str[12], vb_str[12], acc_str[12], v_str[12], i_str[12], pw_str[12], mse_str[16];
    char ratio_str[12], conf_str[10], score_str[10];

    formatJsonFloatOrNull(snap.temperature_c,
        (snap.valid_flags & SENSOR_FLAG_TEMP_VALID)  != 0, 1, t_str,   sizeof(t_str));
    formatJsonFloatOrNull(snap.vibration_g,
        (snap.valid_flags & SENSOR_FLAG_VIB_VALID)   != 0, 3, vb_str,  sizeof(vb_str));
    formatJsonFloatOrNull(snap.accel_mag_g,
        (snap.valid_flags & SENSOR_FLAG_ACCEL_VALID) != 0, 3, acc_str, sizeof(acc_str));
    formatJsonFloatOrNull(snap.voltage_v,
        (snap.valid_flags & SENSOR_FLAG_VOLT_VALID)  != 0, 2, v_str,   sizeof(v_str));
    formatJsonFloatOrNull(snap.current_a,
        (snap.valid_flags & SENSOR_FLAG_CURR_VALID)  != 0, 2, i_str,   sizeof(i_str));
    formatJsonFloatOrNull(snap.power_w,
        (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) != 0 &&
        (snap.valid_flags & SENSOR_FLAG_CURR_VALID) != 0,  1, pw_str,  sizeof(pw_str));
    formatJsonFloatOrNull(ai_res.mse,          ai_res.valid, 6, mse_str,   sizeof(mse_str));
    formatJsonFloatOrNull(ai_res.mse_ratio,    ai_res.valid, 2, ratio_str, sizeof(ratio_str));
    formatJsonFloatOrNull(ai_res.confidence,   ai_res.valid, 2, conf_str,  sizeof(conf_str));
    formatJsonFloatOrNull(ai_res.severity_score, ai_res.valid, 1, score_str, sizeof(score_str));

    const int n = snprintf(
        g_status_buf, sizeof(g_status_buf),
        "{\"type\":\"status\","
        "\"temperature\":%s,\"vibration\":%s,\"accel_mag\":%s,"
        "\"voltage\":%s,\"current\":%s,\"power\":%s,"
        "\"mse\":%s,\"mse_ratio\":%s,\"confidence\":%s,\"score\":%s,"
        "\"grade\":\"%s\",\"trend\":\"%s\","
        "\"status\":\"%s\",\"flags\":%u}\n",
        t_str, vb_str, acc_str,
        v_str, i_str, pw_str,
        mse_str, ratio_str, conf_str, score_str,
        aiGradeToString(ai_res.grade),
        aiTrendToString(ai_res.trend),
        bleStatusString(sys_status),
        static_cast<unsigned int>(snap.valid_flags)
    );
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(g_status_buf)) {
        return false;
    }

    g_status_pending = true;
    return true;
}

bool bleManagerIsConnected() {
    portENTER_CRITICAL(&g_ble_mux);
    const bool c = g_connected;
    portEXIT_CRITICAL(&g_ble_mux);
    return c;
}

bool bleManagerIsSubscribed() {
    portENTER_CRITICAL(&g_ble_mux);
    const bool s = g_subscribed;
    portEXIT_CRITICAL(&g_ble_mux);
    return s;
}

bool bleManagerIsAdvertising() {
    if (!NimBLEDevice::isInitialized()) {
        return false;
    }
    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    return (adv != nullptr) && adv->isAdvertising();
}

uint16_t bleManagerGetNegotiatedMtu() {
    portENTER_CRITICAL(&g_ble_mux);
    const uint16_t mtu = g_negotiated_mtu;
    portEXIT_CRITICAL(&g_ble_mux);
    return mtu;
}

uint32_t bleManagerGetLastTxTimeUs() {
    return g_last_tx_us;
}

BleDiagnostics bleManagerGetDiagnostics() {
    BleDiagnostics diag = {};
    portENTER_CRITICAL(&g_ble_mux);
    diag.rx_dropped_oversize   = g_rx_dropped_oversize;
    diag.rx_dropped_queue_full = g_rx_dropped_queue_full;
    diag.negotiated_mtu        = g_negotiated_mtu;
    diag.connected             = g_connected;
    diag.subscribed            = g_subscribed;
    portEXIT_CRITICAL(&g_ble_mux);

    diag.rx_rejected_invalid = g_rx_rejected_invalid;
    diag.tx_notify_failures  = g_tx_notify_failures;
    diag.last_tx_us          = g_last_tx_us;
    diag.advertising         = bleManagerIsAdvertising();
    return diag;
}