#include "assistant_engine.h"

#include <Arduino.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "sensor_manager.h"
#include "ai_inference.h"
#include "ai_confidence.h"
#include "ai_trend.h"
#include "ai_watchdog.h"
#include "blackbox_manager.h"
#include "nano_lm_engine.h"

namespace {

uint32_t g_last_parse_time_us = 0;

// ============================================================================
// EMBEDDED NLP DATA STRUCTURES & ALGORITHMS (Zero-Heap, Flash Lexicon)
//   1. FNV-1a Compile-Time String Hash + Open-Addressed Hash Index (O(1))
//   2. Rule-Based Morphological Stemmer & Synonym Canonicalizer
//   3. Rolling-Row Bounded Damerau-Levenshtein Fuzzy Typo Matcher (O(L1*L2))
//   4. Fixed 4-Turn Circular Ring Buffer for Conversational Anaphora / Context
// ============================================================================

constexpr size_t   kMaxTokens      = 20U;
constexpr size_t   kMaxTokenLen    = 20U;
constexpr size_t   kHashTableSize  = 256U;
constexpr uint8_t  kHashEmpty      = 0xFFU;
constexpr size_t   kCtxDepth       = 4U;

constexpr uint32_t fnv1a32(const char* s) {
    uint32_t h = 2166136261UL;
    while (*s) {
        h ^= static_cast<uint8_t>(*s++);
        h *= 16777619UL;
    }
    return h;
}

enum LexFlags : uint8_t {
    LEX_EXACT_ONLY  = 0x00U,
    LEX_ALLOW_FUZZY = 0x01U,
    LEX_CONVERSATIONAL = 0x02U
};

struct LexiconEntry {
    const char*      stem;
    uint32_t         hash;
    AssistantCommand cmd;
    uint8_t          weight;
    uint8_t          flags;
};

#define LEX_E(word, cmd, w, fl) { (word), fnv1a32(word), (cmd), (w), (fl) }

// Compact Flash-resident canonical vocabulary (no DRAM/heap allocation for strings)
static constexpr LexiconEntry kLexicon[] = {
    // Sensors
    LEX_E("temperature",  CMD_GET_TEMPERATURE, 12, LEX_ALLOW_FUZZY),
    LEX_E("temp",         CMD_GET_TEMPERATURE, 12, LEX_ALLOW_FUZZY),
    LEX_E("thermocoupl",  CMD_GET_TEMPERATURE, 12, LEX_ALLOW_FUZZY),
    LEX_E("celsius",      CMD_GET_TEMPERATURE, 12, LEX_ALLOW_FUZZY),
    LEX_E("hot",          CMD_GET_TEMPERATURE, 10, LEX_EXACT_ONLY),
    LEX_E("heat",         CMD_GET_TEMPERATURE, 10, LEX_ALLOW_FUZZY),
    LEX_E("vibrat",       CMD_GET_VIBRATION,   12, LEX_ALLOW_FUZZY),
    LEX_E("vibration",    CMD_GET_VIBRATION,   12, LEX_ALLOW_FUZZY),
    LEX_E("shake",        CMD_GET_VIBRATION,   11, LEX_ALLOW_FUZZY),
    LEX_E("mpu6050",      CMD_GET_VIBRATION,   12, LEX_ALLOW_FUZZY),
    LEX_E("mpu",          CMD_GET_VIBRATION,   12, LEX_EXACT_ONLY),
    LEX_E("accel",        CMD_GET_ACCEL_MAG,   12, LEX_ALLOW_FUZZY),
    LEX_E("acceler",      CMD_GET_ACCEL_MAG,   12, LEX_ALLOW_FUZZY),
    LEX_E("voltag",       CMD_GET_VOLTAGE,     12, LEX_ALLOW_FUZZY),
    LEX_E("voltage",      CMD_GET_VOLTAGE,     12, LEX_ALLOW_FUZZY),
    LEX_E("volt",         CMD_GET_VOLTAGE,     12, LEX_ALLOW_FUZZY),
    LEX_E("battery",      CMD_GET_VOLTAGE,     10, LEX_ALLOW_FUZZY),
    LEX_E("power",        CMD_GET_POWER,       14, LEX_ALLOW_FUZZY),
    LEX_E("watt",         CMD_GET_POWER,       14, LEX_ALLOW_FUZZY),
    LEX_E("ina219",       CMD_GET_CURRENT,     12, LEX_ALLOW_FUZZY),
    // AI / Diagnostics / Control
    LEX_E("threshold",    CMD_GET_THRESHOLD,   16, LEX_ALLOW_FUZZY),
    LEX_E("confidenc",    CMD_GET_CONFIDENCE,  18, LEX_ALLOW_FUZZY),
    LEX_E("confidence",   CMD_GET_CONFIDENCE,  18, LEX_ALLOW_FUZZY),
    LEX_E("severit",      CMD_GET_SEVERITY,    18, LEX_ALLOW_FUZZY),
    LEX_E("severity",     CMD_GET_SEVERITY,    18, LEX_ALLOW_FUZZY),
    LEX_E("grade",        CMD_GET_GRADE,       18, LEX_ALLOW_FUZZY),
    LEX_E("trend",        CMD_GET_TREND,       18, LEX_ALLOW_FUZZY),
    LEX_E("drift",        CMD_GET_TREND,       14, LEX_ALLOW_FUZZY),
    LEX_E("rising",       CMD_GET_TREND,       15, LEX_ALLOW_FUZZY),
    LEX_E("watchdog",     CMD_GET_WATCHDOG_STATUS, 22, LEX_ALLOW_FUZZY),
    LEX_E("fusion",       CMD_GET_FUSION_STATE,    22, LEX_ALLOW_FUZZY),
    LEX_E("diagnos",      CMD_RUN_DIAGNOSTICS, 18, LEX_ALLOW_FUZZY),
    LEX_E("diagnostic",   CMD_RUN_DIAGNOSTICS, 18, LEX_ALLOW_FUZZY),
    LEX_E("selftest",     CMD_RUN_DIAGNOSTICS, 18, LEX_ALLOW_FUZZY),
    LEX_E("calibrat",     CMD_GET_CALIBRATION_STATUS, 16, LEX_ALLOW_FUZZY),
    LEX_E("calibrate",    CMD_GET_CALIBRATION_STATUS, 16, LEX_ALLOW_FUZZY),
    LEX_E("uptim",        CMD_GET_UPTIME,      15, LEX_ALLOW_FUZZY),
    LEX_E("uptime",       CMD_GET_UPTIME,      15, LEX_ALLOW_FUZZY),
    LEX_E("bluetooth",    CMD_GET_BLE_STATUS,  16, LEX_ALLOW_FUZZY),
    LEX_E("ble",          CMD_GET_BLE_STATUS,  16, LEX_EXACT_ONLY),
    LEX_E("tinyml",       CMD_GET_MODEL_STATUS,16, LEX_ALLOW_FUZZY),
    LEX_E("model",        CMD_GET_MODEL_STATUS,14, LEX_ALLOW_FUZZY),
    LEX_E("status",       CMD_GET_STATUS,      13, LEX_ALLOW_FUZZY),
    LEX_E("overview",     CMD_GET_STATUS,      12, LEX_ALLOW_FUZZY),
    LEX_E("summary",      CMD_CAR_FULL_REPORT, 12, LEX_ALLOW_FUZZY),
    LEX_E("report",       CMD_CAR_FULL_REPORT, 14, LEX_ALLOW_FUZZY),
    // Car domain
    LEX_E("engin",        CMD_CAR_ENGINE_TEMP, 18, LEX_ALLOW_FUZZY),
    LEX_E("engine",       CMD_CAR_ENGINE_TEMP, 18, LEX_ALLOW_FUZZY),
    LEX_E("coolant",      CMD_CAR_ENGINE_TEMP, 22, LEX_ALLOW_FUZZY),
    LEX_E("overheat",     CMD_CAR_ENGINE_TEMP, 22, LEX_ALLOW_FUZZY),
    LEX_E("radiator",     CMD_CAR_ENGINE_TEMP, 22, LEX_ALLOW_FUZZY),
    LEX_E("alternator",   CMD_CAR_ELECTRICAL,  22, LEX_ALLOW_FUZZY),
    LEX_E("electric",     CMD_CAR_ELECTRICAL,  22, LEX_ALLOW_FUZZY),
    LEX_E("wrong",        CMD_CAR_WHAT_IS_WRONG, 16, LEX_ALLOW_FUZZY),
    LEX_E("repair",       CMD_CAR_HOW_TO_FIX,  20, LEX_ALLOW_FUZZY),
    LEX_E("urgent",       CMD_CAR_URGENCY,     22, LEX_ALLOW_FUZZY),
    // General Conversational & Explainability
    LEX_E("hello",        CMD_GREETING,        20, LEX_ALLOW_FUZZY | LEX_CONVERSATIONAL),
    LEX_E("hey",          CMD_GREETING,        20, LEX_EXACT_ONLY  | LEX_CONVERSATIONAL),
    LEX_E("hi",           CMD_GREETING,        20, LEX_EXACT_ONLY  | LEX_CONVERSATIONAL),
    LEX_E("hola",         CMD_GREETING,        20, LEX_EXACT_ONLY  | LEX_CONVERSATIONAL),
    LEX_E("namaste",      CMD_GREETING,        20, LEX_ALLOW_FUZZY | LEX_CONVERSATIONAL),
    LEX_E("morn",         CMD_GREETING,        14, LEX_EXACT_ONLY  | LEX_CONVERSATIONAL),
    LEX_E("afternoon",    CMD_GREETING,        14, LEX_EXACT_ONLY  | LEX_CONVERSATIONAL),
    LEX_E("even",         CMD_GREETING,        10, LEX_EXACT_ONLY  | LEX_CONVERSATIONAL),
    LEX_E("thank",        CMD_THANKS,          20, LEX_ALLOW_FUZZY | LEX_CONVERSATIONAL),
    LEX_E("thanks",       CMD_THANKS,          20, LEX_ALLOW_FUZZY | LEX_CONVERSATIONAL),
    LEX_E("awesom",       CMD_THANKS,          16, LEX_ALLOW_FUZZY | LEX_CONVERSATIONAL),
    LEX_E("great",        CMD_THANKS,          14, LEX_EXACT_ONLY  | LEX_CONVERSATIONAL),
    LEX_E("cool",         CMD_THANKS,          14, LEX_EXACT_ONLY  | LEX_CONVERSATIONAL),
    LEX_E("nice",         CMD_THANKS,          14, LEX_EXACT_ONLY  | LEX_CONVERSATIONAL),
    LEX_E("bye",          CMD_GOODBYE,         22, LEX_EXACT_ONLY  | LEX_CONVERSATIONAL),
    LEX_E("goodby",       CMD_GOODBYE,         22, LEX_ALLOW_FUZZY | LEX_CONVERSATIONAL),
    LEX_E("goodbye",      CMD_GOODBYE,         22, LEX_ALLOW_FUZZY | LEX_CONVERSATIONAL),
    LEX_E("autoencod",    CMD_EXPLAIN_AI_CONCEPTS, 24, LEX_ALLOW_FUZZY),
    LEX_E("cusum",        CMD_EXPLAIN_AI_CONCEPTS, 26, LEX_ALLOW_FUZZY),
    LEX_E("tinyol",       CMD_EXPLAIN_AI_CONCEPTS, 26, LEX_ALLOW_FUZZY),
    LEX_E("forecast",     CMD_GET_PROGNOSIS,       26, LEX_ALLOW_FUZZY),
    LEX_E("predict",      CMD_GET_PROGNOSIS,       26, LEX_ALLOW_FUZZY),
    LEX_E("prognos",      CMD_GET_PROGNOSIS,       26, LEX_ALLOW_FUZZY),
    LEX_E("rul",          CMD_GET_PROGNOSIS,       24, LEX_EXACT_ONLY),
    LEX_E("ttf",          CMD_GET_PROGNOSIS,       24, LEX_EXACT_ONLY),
    LEX_E("classifi",     CMD_GET_CLASSIFIER,      26, LEX_ALLOW_FUZZY),
    LEX_E("probabilit",   CMD_GET_CLASSIFIER,      24, LEX_ALLOW_FUZZY),
    LEX_E("ensembl",      CMD_GET_CLASSIFIER,      24, LEX_ALLOW_FUZZY),
    LEX_E("storag",       CMD_GET_MEMORY_INFO,     26, LEX_ALLOW_FUZZY),
    LEX_E("memor",        CMD_GET_MEMORY_INFO,     26, LEX_ALLOW_FUZZY),
    LEX_E("flash",        CMD_GET_MEMORY_INFO,     26, LEX_ALLOW_FUZZY),
    LEX_E("heap",         CMD_GET_MEMORY_INFO,     24, LEX_EXACT_ONLY),
    LEX_E("ram",          CMD_GET_MEMORY_INFO,     24, LEX_EXACT_ONLY),
    LEX_E("benchmark",    CMD_RUN_BENCHMARK,       28, LEX_ALLOW_FUZZY),
    LEX_E("help",         CMD_HELP,            16, LEX_ALLOW_FUZZY),
    LEX_E("command",      CMD_HELP,            14, LEX_ALLOW_FUZZY)
};

static constexpr size_t kLexiconCount = sizeof(kLexicon) / sizeof(kLexicon[0]);
static_assert(kLexiconCount < 250U, "kHashTableSize must exceed kLexiconCount");

uint8_t g_hash_table[kHashTableSize];
bool    g_hash_ready = false;

void ensureLexiconHashTable() {
    if (g_hash_ready) return;
    memset(g_hash_table, kHashEmpty, sizeof(g_hash_table));
    for (size_t i = 0; i < kLexiconCount; ++i) {
        size_t slot = static_cast<size_t>(kLexicon[i].hash & (kHashTableSize - 1U));
        while (g_hash_table[slot] != kHashEmpty) {
            slot = (slot + 1U) & (kHashTableSize - 1U);
        }
        g_hash_table[slot] = static_cast<uint8_t>(i);
    }
    g_hash_ready = true;
}

// 4-Turn Circular Conversation Context Ring Buffer
enum DialogTopic : uint8_t {
    TOPIC_NONE = 0,
    TOPIC_TEMP,
    TOPIC_VIB,
    TOPIC_VOLT,
    TOPIC_CURR,
    TOPIC_POWER,
    TOPIC_AI,
    TOPIC_CAR,
    TOPIC_SYS
};

struct DialogTurn {
    AssistantCommand cmd;
    DialogTopic      topic;
};

DialogTurn g_ctx_ring[kCtxDepth] = {};
uint8_t    g_ctx_head  = 0U;
uint8_t    g_ctx_count = 0U;

DialogTopic topicForCommand(AssistantCommand cmd) {
    switch (cmd) {
        case CMD_GET_TEMPERATURE:
        case CMD_CAR_ENGINE_TEMP:
            return TOPIC_TEMP;
        case CMD_GET_VIBRATION:
        case CMD_GET_ACCEL_MAG:
        case CMD_CAR_VIBRATION:
            return TOPIC_VIB;
        case CMD_GET_VOLTAGE:
        case CMD_CAR_BATTERY:
            return TOPIC_VOLT;
        case CMD_GET_CURRENT:
        case CMD_CAR_ELECTRICAL:
            return TOPIC_CURR;
        case CMD_GET_POWER:
            return TOPIC_POWER;
        case CMD_GET_AI_STATUS:
        case CMD_GET_THRESHOLD:
        case CMD_GET_CONFIDENCE:
        case CMD_GET_SEVERITY:
        case CMD_GET_GRADE:
        case CMD_GET_TREND:
        case CMD_GET_FEATURE_ERRORS:
        case CMD_EXPLAIN_LAST_ANOMALY:
        case CMD_EXPLAIN_AI_CONCEPTS:
        case CMD_GET_WATCHDOG_STATUS:
        case CMD_GET_FUSION_STATE:
        case CMD_GET_PROGNOSIS:
        case CMD_GET_CLASSIFIER:
        case CMD_RUN_BENCHMARK:
            return TOPIC_AI;
        case CMD_CAR_IS_IT_SAFE_TO_DRIVE:
        case CMD_CAR_WHAT_IS_WRONG:
        case CMD_CAR_HOW_TO_FIX:
        case CMD_CAR_URGENCY:
        case CMD_CAR_FULL_REPORT:
        case CMD_CAR_GENERAL_CHECK:
        case CMD_GET_STATUS:
            return TOPIC_CAR;
        default:
            return TOPIC_SYS;
    }
}

void pushDialogTurn(AssistantCommand cmd) {
    if (cmd == CMD_UNKNOWN || cmd == CMD_THANKS || cmd == CMD_GOODBYE) return;
    g_ctx_ring[g_ctx_head] = {cmd, topicForCommand(cmd)};
    g_ctx_head = static_cast<uint8_t>((g_ctx_head + 1U) % kCtxDepth);
    if (g_ctx_count < kCtxDepth) g_ctx_count++;
}

DialogTurn getLastDialogTurn() {
    if (g_ctx_count == 0U) return {CMD_UNKNOWN, TOPIC_NONE};
    const uint8_t prev_idx = static_cast<uint8_t>((g_ctx_head + kCtxDepth - 1U) % kCtxDepth);
    return g_ctx_ring[prev_idx];
}

// Lightweight rule-based English stemmer + informal slang normalization
void stemToken(const char* src, char* dst, size_t dst_len) {
    if (!src || !dst || dst_len < 4U) return;
    snprintf(dst, dst_len, "%s", src);

    // Slang / SMS contractions
    if (strcmp(dst, "whats") == 0)  { strncpy(dst, "what", dst_len - 1U); return; }
    if (strcmp(dst, "thx") == 0 || strcmp(dst, "tx") == 0 || strcmp(dst, "ty") == 0) {
        strncpy(dst, "thanks", dst_len - 1U); return;
    }
    if (strcmp(dst, "r") == 0)      { strncpy(dst, "are", dst_len - 1U); return; }
    if (strcmp(dst, "u") == 0)      { strncpy(dst, "you", dst_len - 1U); return; }
    if (strcmp(dst, "hru") == 0)    { strncpy(dst, "how", dst_len - 1U); return; }
    if (strcmp(dst, "sup") == 0)    { strncpy(dst, "whats", dst_len - 1U); return; }

    size_t len = strlen(dst);
    if (len > 5U && strcmp(dst + len - 3U, "ing") == 0) {
        dst[len - 3U] = '\0';
    } else if (len > 4U && strcmp(dst + len - 2U, "ed") == 0) {
        dst[len - 2U] = '\0';
    } else if (len > 4U && strcmp(dst + len - 2U, "es") == 0 &&
               dst[len - 3U] != 'i') {
        dst[len - 2U] = '\0';
    } else if (len > 4U && dst[len - 1U] == 's' && dst[len - 2U] != 's') {
        dst[len - 1U] = '\0';
    }
}

size_t tokenizeNorm(const char* norm,
                    char raw_toks[kMaxTokens][kMaxTokenLen],
                    char stem_toks[kMaxTokens][kMaxTokenLen]) {
    size_t count = 0U;
    if (!norm) return 0U;
    size_t i = 0U;
    while (norm[i] != '\0' && count < kMaxTokens) {
        while (norm[i] == ' ') ++i;
        if (norm[i] == '\0') break;
        size_t tlen = 0U;
        while (norm[i] != '\0' && norm[i] != ' ' && tlen < kMaxTokenLen - 1U) {
            raw_toks[count][tlen++] = norm[i++];
        }
        while (norm[i] != '\0' && norm[i] != ' ') ++i;
        raw_toks[count][tlen] = '\0';
        stemToken(raw_toks[count], stem_toks[count], kMaxTokenLen);
        count++;
    }
    return count;
}

// Rolling 3-row Optimal String Alignment (Damerau-Levenshtein) bounded by max_edits
uint8_t damerauBounded(const char* a, const char* b, uint8_t max_edits) {
    const size_t la = strlen(a);
    const size_t lb = strlen(b);
    if (la >= kMaxTokenLen || lb >= kMaxTokenLen) return max_edits + 1U;
    const size_t diff = (la > lb) ? (la - lb) : (lb - la);
    if (diff > max_edits) return max_edits + 1U;

    uint8_t prev2[kMaxTokenLen]{};
    uint8_t prev1[kMaxTokenLen]{};
    uint8_t curr[kMaxTokenLen]{};

    for (size_t j = 0U; j <= lb; ++j) prev1[j] = static_cast<uint8_t>(j);

    for (size_t i = 1U; i <= la; ++i) {
        curr[0] = static_cast<uint8_t>(i);
        uint8_t row_min = curr[0];
        for (size_t j = 1U; j <= lb; ++j) {
            const uint8_t cost = (a[i - 1U] == b[j - 1U]) ? 0U : 1U;
            uint8_t best = static_cast<uint8_t>(prev1[j] + 1U);
            const uint8_t ins = static_cast<uint8_t>(curr[j - 1U] + 1U);
            const uint8_t sub = static_cast<uint8_t>(prev1[j - 1U] + cost);
            if (ins < best) best = ins;
            if (sub < best) best = sub;
            if (i > 1U && j > 1U && a[i - 1U] == b[j - 2U] && a[i - 2U] == b[j - 1U]) {
                const uint8_t trans = static_cast<uint8_t>(prev2[j - 2U] + cost);
                if (trans < best) best = trans;
            }
            curr[j] = best;
            if (best < row_min) row_min = best;
        }
        if (row_min > max_edits) return max_edits + 1U;
        for (size_t j = 0U; j <= lb; ++j) {
            prev2[j] = prev1[j];
            prev1[j] = curr[j];
        }
    }
    return prev1[lb];
}

void normalizeQuestion(const char* src, char* dst, size_t dst_size) {
    if (!dst || dst_size < 4) return;
    size_t pos = 0;
    dst[pos++]      = ' ';
    bool prev_space = true;

    if (src) {
        for (size_t i = 0; src[i] != '\0' && pos < dst_size - 2; ++i) {
            const unsigned char ch = static_cast<unsigned char>(src[i]);
            if (isalnum(ch)) {
                dst[pos++]  = static_cast<char>(tolower(ch));
                prev_space  = false;
            } else if (!prev_space) {
                dst[pos++]  = ' ';
                prev_space  = true;
            }
        }
    }
    if (!prev_space && pos < dst_size - 1) dst[pos++] = ' ';
    dst[pos] = '\0';
}

// Zero-heap SMS/chat shorthand normalizer (operates on space-padded lowercase norm)
void expandChatShorthand(char* norm, size_t norm_size) {
    if (!norm || norm_size < 8U) return;
    struct ShorthandPair { const char* src; const char* dst; };
    static constexpr ShorthandPair kMap[] = {
        { "u",    "you" },
        { "ur",   "your" },
        { "r",    "are" },
        { "wat",  "what" },
        { "wht",  "what" },
        { "hw",   "how" },
        { "cn",   "can" },
        { "pls",  "please" },
        { "plz",  "please" },
        { "thx",  "thanks" },
        { "ty",   "thanks" },
        { "tq",   "thanks" },
        { "abt",  "about" },
        { "wru",  "who are you" },
        { "hru",  "how are you" },
        { "wyd",  "what can you do" },
        { "gm",   "good morning" },
        { "gn",   "good night" }
    };
    char out[ASSISTANT_MAX_QUESTION_LEN + 32];
    size_t opos = 0U;
    out[opos++] = ' ';

    size_t i = 0U;
    while (norm[i] != '\0') {
        while (norm[i] == ' ') ++i;
        if (norm[i] == '\0') break;
        const size_t start = i;
        while (norm[i] != '\0' && norm[i] != ' ') ++i;
        const size_t wlen = i - start;

        const char* rep = nullptr;
        for (size_t k = 0U; k < sizeof(kMap) / sizeof(kMap[0]); ++k) {
            if (strlen(kMap[k].src) == wlen && strncmp(norm + start, kMap[k].src, wlen) == 0) {
                rep = kMap[k].dst;
                break;
            }
        }
        const char* emit = rep ? rep : (norm + start);
        const size_t elen = rep ? strlen(rep) : wlen;
        if (opos + elen + 2U < sizeof(out) && opos + elen + 2U < norm_size) {
            memcpy(out + opos, emit, elen);
            opos += elen;
            out[opos++] = ' ';
        }
    }
    out[opos] = '\0';
    const size_t copy_len = (opos < norm_size - 1U) ? opos : (norm_size - 1U);
    memcpy(norm, out, copy_len);
    norm[copy_len] = '\0';
}

inline bool hasSub(const char* norm, const char* pat) {
    return (strstr(norm, pat) != nullptr);
}

bool hasWord(const char* norm, const char* word) {
    char padded[32];
    const int n = snprintf(padded, sizeof(padded), " %s ", word);
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(padded)) return false;
    return (strstr(norm, padded) != nullptr);
}

void formatFloatOrNA(float v, bool valid, int decimals, char* buf, size_t len) {
    if (!valid || isnan(v) || isinf(v)) {
        snprintf(buf, len, "N/A");
    } else {
        snprintf(buf, len, "%.*f", decimals, v);
    }
}

const char* stripPrefixCI(const char* src, const char* prefix) {
    if (!src || !prefix) return nullptr;
    while (*src == ' ' || *src == '\t') ++src;
    size_t i = 0U;
    while (prefix[i] != '\0') {
        if (tolower(static_cast<unsigned char>(src[i])) !=
            tolower(static_cast<unsigned char>(prefix[i]))) {
            return nullptr;
        }
        ++i;
    }
    const char* rest = src + i;
    while (*rest == ' ' || *rest == '\t' || *rest == ':') ++rest;
    return (*rest != '\0') ? rest : nullptr;
}

// ============================================================================
// ZERO-HEAP ARITHMETIC & UNIT CONVERSION ENGINE (Exact C++ Evaluator)
// ============================================================================
struct CalcParser {
    const char* p;
    bool        ok;

    void skipWs() {
        while (*p == ' ' || *p == '\t') ++p;
    }

    double parseExpr() {
        double v = parseTerm();
        while (ok) {
            skipWs();
            if (*p == '+') { ++p; v += parseTerm(); }
            else if (*p == '-') { ++p; v -= parseTerm(); }
            else break;
        }
        return v;
    }

    double parseTerm() {
        double v = parsePower();
        while (ok) {
            skipWs();
            if (*p == '*' || *p == 'x' || *p == 'X') {
                ++p; v *= parsePower();
            } else if (*p == '/') {
                ++p;
                double d = parsePower();
                if (fabs(d) < 1e-12) { ok = false; return 0.0; }
                v /= d;
            } else break;
        }
        return v;
    }

    double parsePower() {
        double base = parseUnary();
        skipWs();
        if (ok && *p == '^') {
            ++p;
            double exp_v = parseUnary();
            base = pow(base, exp_v);
        }
        return base;
    }

    double parseUnary() {
        skipWs();
        if (*p == '+') { ++p; return parseUnary(); }
        if (*p == '-') { ++p; return -parseUnary(); }
        if (strncmp(p, "sqrt", 4) == 0 && !isalpha(static_cast<unsigned char>(p[4]))) {
            p += 4;
            skipWs();
            double v = (*p == '(') ? parsePrimary() : parseUnary();
            if (v < 0.0) { ok = false; return 0.0; }
            return sqrt(v);
        }
        return parsePrimary();
    }

    double parsePrimary() {
        skipWs();
        if (*p == '(') {
            ++p;
            double v = parseExpr();
            skipWs();
            if (*p == ')') ++p;
            else ok = false;
            return v;
        }
        char* endp = nullptr;
        double val = strtod(p, &endp);
        if (endp == p) { ok = false; return 0.0; }
        p = endp;
        return val;
    }
};

bool tryEvaluateMathOrUnit(const char* raw, char* out_buf, size_t out_cap) {
    if (!raw || !out_buf || out_cap < 16U) return false;

    // Strip optional natural prefixes ("calc ", "calculate ", "what is ", "compute ")
    const char* s = raw;
    const char* pfx = stripPrefixCI(s, "calculate ");
    if (!pfx) pfx = stripPrefixCI(s, "calc ");
    if (!pfx) pfx = stripPrefixCI(s, "compute ");
    if (!pfx) pfx = stripPrefixCI(s, "what is ");
    if (!pfx) pfx = stripPrefixCI(s, "whats ");
    if (!pfx) pfx = stripPrefixCI(s, "convert ");
    if (!pfx) pfx = stripPrefixCI(s, "solve ");
    if (pfx) s = pfx;
    while (*s == ' ' || *s == '\t') ++s;

    // 1. Check unit conversions: "<num> c to f", "<num> f to c", "<num> km to miles", "<num> miles to km"
    char* endp = nullptr;
    const double num = strtod(s, &endp);
    if (endp != s) {
        char tail[48];
        size_t ti = 0U;
        for (const char* q = endp; *q != '\0' && ti + 1U < sizeof(tail); ++q) {
            const unsigned char ch = static_cast<unsigned char>(*q);
            if (isalnum(ch) || ch == ' ') tail[ti++] = static_cast<char>(tolower(ch));
        }
        tail[ti] = '\0';
        const char* t = tail;
        while (*t == ' ') ++t;
        if (strcmp(t, "c to f") == 0 || strcmp(t, "celsius to fahrenheit") == 0) {
            const double f = num * 9.0 / 5.0 + 32.0;
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f C = %.2f F.", num, f);
            return true;
        }
        if (strcmp(t, "f to c") == 0 || strcmp(t, "fahrenheit to celsius") == 0) {
            const double c = (num - 32.0) * 5.0 / 9.0;
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f F = %.2f C.", num, c);
            return true;
        }
        if (strcmp(t, "km to miles") == 0 || strcmp(t, "km to mi") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f km = %.2f miles.", num, num * 0.621371);
            return true;
        }
        if (strcmp(t, "miles to km") == 0 || strcmp(t, "mi to km") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f miles = %.2f km.", num, num * 1.609344);
            return true;
        }
        if (strcmp(t, "kg to lbs") == 0 || strcmp(t, "kg to lb") == 0 || strcmp(t, "kg to pounds") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f kg = %.2f lbs.", num, num * 2.20462);
            return true;
        }
        if (strcmp(t, "lbs to kg") == 0 || strcmp(t, "lb to kg") == 0 || strcmp(t, "pounds to kg") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f lbs = %.2f kg.", num, num / 2.20462);
            return true;
        }
        if (strcmp(t, "mph to kmh") == 0 || strcmp(t, "mph to kph") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f mph = %.2f km/h.", num, num * 1.609344);
            return true;
        }
        if (strcmp(t, "kmh to mph") == 0 || strcmp(t, "kph to mph") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f km/h = %.2f mph.", num, num / 1.609344);
            return true;
        }
        if (strcmp(t, "m to km") == 0 || strcmp(t, "meters to km") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f m = %.4f km.", num, num / 1000.0);
            return true;
        }
        if (strcmp(t, "km to m") == 0 || strcmp(t, "km to meters") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f km = %.2f m.", num, num * 1000.0);
            return true;
        }
        if (strcmp(t, "cm to in") == 0 || strcmp(t, "cm to inch") == 0 || strcmp(t, "cm to inches") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f cm = %.2f inches.", num, num / 2.54);
            return true;
        }
        if (strcmp(t, "in to cm") == 0 || strcmp(t, "inch to cm") == 0 || strcmp(t, "inches to cm") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f inches = %.2f cm.", num, num * 2.54);
            return true;
        }
        if (strcmp(t, "ft to m") == 0 || strcmp(t, "feet to m") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f ft = %.2f m.", num, num * 0.3048);
            return true;
        }
        if (strcmp(t, "m to ft") == 0 || strcmp(t, "m to feet") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f m = %.2f ft.", num, num / 0.3048);
            return true;
        }
        if (strcmp(t, "bar to psi") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f bar = %.2f psi.", num, num * 14.5038);
            return true;
        }
        if (strcmp(t, "psi to bar") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f psi = %.2f bar.", num, num / 14.5038);
            return true;
        }
        if (strcmp(t, "l to gal") == 0 || strcmp(t, "liters to gal") == 0 || strcmp(t, "liters to gallons") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f L = %.2f US gal.", num, num * 0.264172);
            return true;
        }
        if (strcmp(t, "gal to l") == 0 || strcmp(t, "gallons to l") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f US gal = %.2f L.", num, num / 0.264172);
            return true;
        }
        if (strcmp(t, "kw to hp") == 0 || strcmp(t, "kilowatts to horsepower") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f kW = %.2f hp.", num, num * 1.34102);
            return true;
        }
        if (strcmp(t, "hp to kw") == 0 || strcmp(t, "horsepower to kilowatts") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f hp = %.2f kW.", num, num / 1.34102);
            return true;
        }
        if (strcmp(t, "nm to lbft") == 0 || strcmp(t, "nm to lb ft") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f Nm = %.2f lb-ft.", num, num * 0.737562);
            return true;
        }
        if (strcmp(t, "lbft to nm") == 0 || strcmp(t, "lb ft to nm") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f lb-ft = %.2f Nm.", num, num / 0.737562);
            return true;
        }
        if (strcmp(t, "kml to mpg") == 0 || strcmp(t, "km l to mpg") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f km/L = %.2f mpg.", num, num * 2.35215);
            return true;
        }
        if (strcmp(t, "mpg to kml") == 0 || strcmp(t, "mpg to km l") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f mpg = %.2f km/L.", num, num / 2.35215);
            return true;
        }
        if (strcmp(t, "kpa to psi") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f kPa = %.2f psi.", num, num * 0.145038);
            return true;
        }
        if (strcmp(t, "psi to kpa") == 0) {
            snprintf(out_buf, out_cap, "Unit Conversion: %.2f psi = %.2f kPa.", num, num / 0.145038);
            return true;
        }
        // Percentage math: "<num>% of <val>" or "<num> percent of <val>"
        {
            const char* p_of = strstr(endp, "% of ");
            size_t skip = 5U;
            if (!p_of) { p_of = strstr(endp, " percent of "); skip = 12U; }
            if (p_of) {
                char* end2 = nullptr;
                const double base_v = strtod(p_of + skip, &end2);
                if (end2 != p_of + skip) {
                    const double ans = (num / 100.0) * base_v;
                    if (fabs(ans - round(ans)) < 1e-6) {
                        snprintf(out_buf, out_cap, "Result: %.0f (%.2f%% of %.2f).", round(ans), num, base_v);
                    } else {
                        snprintf(out_buf, out_cap, "Result: %.2f (%.2f%% of %.2f).", ans, num, base_v);
                    }
                    return true;
                }
            }
        }
    }

    // 2. Check arithmetic expression: must contain digits and an operator/sqrt, no stray words
    char expr[96];
    size_t ei = 0U;
    bool has_digit = false;
    bool has_op    = false;
    for (const char* q = s; *q != '\0' && ei + 1U < sizeof(expr); ++q) {
        const char ch = *q;
        if (ch == '?' || ch == '=') continue;
        if (isdigit(static_cast<unsigned char>(ch))) has_digit = true;
        if (ch == '+' || ch == '-' || ch == '*' || ch == '/' || ch == '^') has_op = true;
        expr[ei++] = static_cast<char>(tolower(static_cast<unsigned char>(ch)));
    }
    expr[ei] = '\0';
    if (strstr(expr, "sqrt") != nullptr) has_op = true;
    if (!has_digit || !has_op) return false;

    CalcParser cp{expr, true};
    const double ans_val = cp.parseExpr();
    cp.skipWs();
    if (!cp.ok || *cp.p != '\0' || isnan(ans_val) || isinf(ans_val)) return false;

    if (fabs(ans_val - round(ans_val)) < 1e-6 && fabs(ans_val) < 1e12) {
        snprintf(out_buf, out_cap, "Calc: %s = %.0f", expr, ans_val);
    } else {
        snprintf(out_buf, out_cap, "Calc: %s = %.4f", expr, ans_val);
    }
    return true;
}

} // namespace

// ============================================================================
// COMMAND PARSER (Hash Inverted Index + Stemming + Fuzzy Edit + Context Ring)
// ============================================================================

AssistantCommand assistantParseCommand(const char* raw_question) {
    ensureLexiconHashTable();
    char norm[ASSISTANT_MAX_QUESTION_LEN + 32];
    normalizeQuestion(raw_question, norm, sizeof(norm));
    if (strlen(norm) <= 2) return CMD_UNKNOWN;
    expandChatShorthand(norm, sizeof(norm));

    // v10.0 Self-Explanatory Structured Menus & Demo Guide
    if (strcmp(norm, "menu") == 0 || strcmp(norm, "commands") == 0 ||
        strcmp(norm, "features") == 0 || strcmp(norm, "guide") == 0) {
        return CMD_HELP;
    }
    if (hasSub(norm, "menu sensors") || hasSub(norm, "sensor commands") ||
        hasSub(norm, "menu games") || strcmp(norm, "games") == 0 || hasSub(norm, "play a game") ||
        hasSub(norm, "menu tools") || strcmp(norm, "tools") == 0 || strcmp(norm, "utilities") == 0 ||
        hasSub(norm, "menu chat") || hasSub(norm, "chat commands") ||
        hasSub(norm, "menu topics") || hasSub(norm, "menu knowledge") || strcmp(norm, "topics") == 0 ||
        strcmp(norm, "demo") == 0 || hasSub(norm, "judge demo") || hasSub(norm, "demo script")) {
        return CMD_NANOLM_GENERAL;
    }

    // v9.0 Explicit Offline Brain Tools bypass telemetry keyword scoring
    if (stripPrefixCI(raw_question, "morse ") || stripPrefixCI(raw_question, "reverse ") ||
        (stripPrefixCI(raw_question, "compound ") && isdigit(static_cast<unsigned char>(stripPrefixCI(raw_question, "compound ")[0])))) {
        return CMD_NANOLM_GENERAL;
    }

    // Explicit NanoGPT-MQA / NanoEmbed-RAG prefixes bypass telemetry keyword scoring
    if (stripPrefixCI(raw_question, "gpt ") || stripPrefixCI(raw_question, "nanogpt ") ||
        stripPrefixCI(raw_question, "ask gpt ") || (stripPrefixCI(raw_question, "generate ") && !hasSub(norm, "password") && !hasSub(norm, "pin"))) {
        return CMD_NANOGPT_CHAT;
    }
    if (stripPrefixCI(raw_question, "rag ") || stripPrefixCI(raw_question, "knowledge ")) {
        return CMD_NANORAG_QUERY;
    }
    {
        char calc_probe[64];
        if (tryEvaluateMathOrUnit(raw_question, calc_probe, sizeof(calc_probe))) {
            return CMD_CALCULATOR;
        }
    }

    // Neuro-Symbolic v5.2 Direct-Route Guard:
    // 1) OBD-II DTC codes (p0300, p0171, p0420, etc.) -> always NanoLM
    // 2) Emergency & First Aid queries -> always NanoLM (never hijacked by HELP/TEMP)
    // 3) Physical symptom troubleshooting (including typos) -> Causal Expert AI
    // 4) Definitional / encyclopedic queries (non-ECU) -> NanoLM (prevents ECU hijacks)
    {
        // (1) Detect standalone OBD-II DTC token [p|b|c|u][0-9]{4}
        bool has_dtc = false;
        for (size_t i = 0U; norm[i] != '\0'; ++i) {
            const char c = norm[i];
            const bool prev_ok = (i == 0U || norm[i - 1U] == ' ');
            if (prev_ok && (c == 'p' || c == 'b' || c == 'c' || c == 'u') &&
                isdigit(static_cast<unsigned char>(norm[i + 1U])) &&
                isdigit(static_cast<unsigned char>(norm[i + 2U])) &&
                isdigit(static_cast<unsigned char>(norm[i + 3U])) &&
                isdigit(static_cast<unsigned char>(norm[i + 4U])) &&
                (norm[i + 5U] == ' ' || norm[i + 5U] == '\0')) {
                has_dtc = true;
                break;
            }
        }
        if (hasSub(norm, "inference speed") || hasSub(norm, "run benchmark")) return CMD_RUN_BENCHMARK;
        if (has_dtc) return CMD_NANOLM_GENERAL;
        if (hasSub(norm, "cool fact") || hasSub(norm, "fun fact")) return CMD_NANOLM_GENERAL;

        // (2) Emergency & First Aid priority
        const bool is_emergency =
            hasSub(norm, "first aid") || hasWord(norm, "cpr") || hasSub(norm, "chok") ||
            hasSub(norm, "heimlich") || hasSub(norm, "bleed") || hasSub(norm, "blood") ||
            hasSub(norm, "bandage") || hasSub(norm, "snake") || hasSub(norm, "snakbite") ||
            hasSub(norm, "heatstroke") || hasSub(norm, "heatstorke") || hasSub(norm, "sunstroke") ||
            hasSub(norm, "body temp") || hasSub(norm, "extinguish") || hasWord(norm, "burn") ||
            hasSub(norm, "classes of fire") || hasSub(norm, "helpline") ||
            hasSub(norm, "ambulance") || hasWord(norm, "police") ||
            hasSub(norm, "fire brigade") || hasSub(norm, "electrical fire") ||
            hasSub(norm, "nosebleed") || hasSub(norm, "sprain") ||
            hasSub(norm, "electric shock") || hasSub(norm, "hypothermia") ||
            hasSub(norm, "faint") || hasSub(norm, "seizure") ||
            hasSub(norm, "anaphylaxis") || hasSub(norm, "epipen") ||
            hasSub(norm, "fracture") || hasSub(norm, "broken bone") ||
            hasSub(norm, "short circuit fire") || hasSub(norm, "fire water") ||
            hasSub(norm, "shivering") || hasSub(norm, "cold exposure") ||
            hasSub(norm, "stroke") || hasSub(norm, "heart attack") ||
            hasSub(norm, "asthma") || hasSub(norm, "hypoglycemia") ||
            hasSub(norm, "low blood sugar") || hasSub(norm, "dog bite") ||
            hasSub(norm, "bee sting") || hasSub(norm, "concussion") ||
            hasSub(norm, "carbon monoxide") || hasSub(norm, "earthquake") ||
            hasSub(norm, "lightning") || hasSub(norm, "submerged") ||
            hasSub(norm, "hydrolock") || hasSub(norm, "ors formula");
        if (is_emergency) return CMD_NANOLM_GENERAL;

        // (3) Physical symptom troubleshooting (Causal Expert System)
        const bool has_symptom_cue =
            hasSub(norm, "sound") || hasSub(norm, "nois") || hasSub(norm, "rattl") ||
            hasSub(norm, "squeak") || hasSub(norm, "squeal") || hasSub(norm, "knock") ||
            hasSub(norm, "tick") || hasSub(norm, "clunk") || hasSub(norm, "grind") ||
            hasSub(norm, "ping") || hasSub(norm, "smoke") || hasSub(norm, "steam") ||
            hasSub(norm, "smell") || hasSub(norm, "leak") || hasSub(norm, "drip") ||
            hasSub(norm, "spongy") || hasSub(norm, "slip") || hasSub(norm, "stall") ||
            hasSub(norm, "rough idle") || hasSub(norm, "wont start") || hasSub(norm, "won t start") ||
            hasSub(norm, "crank") || hasSub(norm, "puls") || hasSub(norm, "brake") ||
            hasSub(norm, "brak") || hasSub(norm, "steering") || hasSub(norm, "sterng") ||
            hasSub(norm, "tyre") || hasSub(norm, "tire") || hasSub(norm, "puncture") ||
            hasSub(norm, "gearbox") || hasSub(norm, "gerbox") || hasSub(norm, "clutch") ||
            hasSub(norm, "cluch") || hasSub(norm, "suspension") || hasSub(norm, "suspnsion") ||
            hasSub(norm, "exhaust") || hasSub(norm, "exhast") || hasSub(norm, "exaust") ||
            hasSub(norm, "silencer") || hasSub(norm, "silncer") || hasSub(norm, "muffler") ||
            hasSub(norm, "engne") || hasSub(norm, "engien") || hasSub(norm, "coolnt") ||
            hasSub(norm, "headlight") || hasSub(norm, "mileage") || hasSub(norm, "hard shift") ||
            hasSub(norm, "bonnet") || hasSub(norm, "hood") || hasSub(norm, "gauge in red") ||
            hasSub(norm, "overheating what") || hasSub(norm, "overheating fast") ||
            hasSub(norm, "shaking") || hasSub(norm, "shakes") || hasSub(norm, "vibrate") ||
            hasSub(norm, "steerin") || hasSub(norm, "needle going to red") ||
            hasSub(norm, "losing power") || hasSub(norm, "uphill") ||
            hasSub(norm, "misfire") || hasSub(norm, "sparkplug") ||
            hasSub(norm, "rpm dropping") || hasSub(norm, "hard to turn") ||
            hasSub(norm, "blown fuse") || hasSub(norm, "coolant leak") ||
            hasSub(norm, "vibrating") || hasSub(norm, "boiling") ||
            hasSub(norm, "red zone") || hasSub(norm, "loss of engine power") ||
            hasSub(norm, "sluggish acceleration") || hasSub(norm, "temperature gauge") ||
            hasSub(norm, "warning light") || hasSub(norm, "dashboard") ||
            (hasWord(norm, "oil") && !hasWord(norm, "temp")) ||
            (hasWord(norm, "ac") && (hasSub(norm, "smell") || hasSub(norm, "warm") || hasSub(norm, "cool") || hasSub(norm, "hot")));
        if (has_symptom_cue && !hasWord(norm, "status") && !hasWord(norm, "sensor") && !hasWord(norm, "mse")) {
            return CMD_NANOLM_GENERAL;
        }

        // (4) Encyclopedic / definitional / non-ECU queries -> NanoLM (avoid ECU telemetry hijack)
        const bool is_live_ecu_metric =
            hasSub(norm, "what is temp") || hasSub(norm, "what is battery") ||
            hasSub(norm, "what is volt") || hasSub(norm, "what is current") ||
            hasSub(norm, "what is power") || hasSub(norm, "what is vibrat") ||
            hasSub(norm, "what is mse") || hasSub(norm, "what is threshold") ||
            hasSub(norm, "what is severity") || hasSub(norm, "what is grade") ||
            hasSub(norm, "what is trend") || hasSub(norm, "what is wrong") ||
            hasSub(norm, "what is your name") || hasSub(norm, "what is your purpose") ||
            hasSub(norm, "what is my ") || hasSub(norm, "how is my car") ||
            hasSub(norm, "how do you work") || hasSub(norm, "how does ai work");
        const bool is_knowledge_lead =
            hasSub(norm, " what is ") || hasSub(norm, " what are ") ||
            hasSub(norm, " what does ") || hasSub(norm, " how does ") ||
            hasSub(norm, " how do ") || hasSub(norm, " explain ") ||
            hasSub(norm, " define ") || hasSub(norm, " describe ") ||
            hasSub(norm, " tell me about ") || hasSub(norm, " what do you know about ") ||
            hasSub(norm, " who is ") || hasSub(norm, " why do ") ||
            hasSub(norm, " why are ") || hasSub(norm, " why quantize ") ||
            hasSub(norm, " when to ") || hasSub(norm, " difference between ") ||
            hasSub(norm, " please answer ") || hasSub(norm, " translate ") ||
            hasSub(norm, " recipe ") || hasSub(norm, " weather ") ||
            hasSub(norm, " netflix ") || hasSub(norm, " minecraft ") ||
            hasSub(norm, " rubiks ") || hasSub(norm, " pnr ") ||
            hasSub(norm, " rcb ") || hasSub(norm, " cricket score ") || hasSub(norm, " electricity bill") ||
            hasSub(norm, " metro ") || hasSub(norm, " bus ticket") || hasSub(norm, " hotel ") ||
            hasSub(norm, " amazon ") || hasSub(norm, " flipkart ") || hasSub(norm, " zomato ") ||
            hasSub(norm, " swiggy ") || hasSub(norm, " redbus ") || hasSub(norm, " bookmyshow ") ||
            hasSub(norm, " how was blackbox built") || hasSub(norm, " how do all models") ||
            hasSub(norm, " vs ") || hasSub(norm, " versus ") ||
            hasSub(norm, " causes of ") || hasSub(norm, " misfire causes") ||
            hasSub(norm, " radiator fan") || hasSub(norm, " air filter") ||
            hasSub(norm, " thermal runaway") || hasSub(norm, " lipo") ||
            hasSub(norm, " li ion") || hasSub(norm, " 18650") || hasSub(norm, " lithium ") ||
            hasSub(norm, " decoupling") || hasSub(norm, " probability") ||
            hasSub(norm, " formula") || hasSub(norm, " history of ") ||
            hasSub(norm, " brief history") || hasSub(norm, " event horizon") ||
            hasSub(norm, " hawking") || hasSub(norm, " log base") ||
            hasSub(norm, " natural log") || hasSub(norm, " independent events") ||
            hasSub(norm, " prefix tree") || hasSub(norm, " brownout") ||
            hasSub(norm, " cmos ") || hasSub(norm, " microwave") ||
            hasSub(norm, " heat pump") || hasSub(norm, " ballast") ||
            hasSub(norm, " great pyramid") || hasSub(norm, " captain cool") ||
            hasSub(norm, " tendulkar") || hasSub(norm, " siren pitch") ||
            hasSub(norm, " photovoltaic") || hasSub(norm, " global warming") ||
            hasSub(norm, " atoms ") || hasSub(norm, " normal distribution") ||
            hasSub(norm, " stay safe online") || hasSub(norm, " reed solomon") ||
            hasSub(norm, " cooling fan relay") || hasSub(norm, " battery management") ||
            hasSub(norm, " jump start") || hasSub(norm, " fuel economy") ||
            hasSub(norm, " engine control unit") || hasSub(norm, " engine not starting") ||
            hasSub(norm, " overheats in traffic") || hasSub(norm, " overheats while driving") ||
            hasSub(norm, " unreal engine") || hasSub(norm, " godot engine") ||
            hasSub(norm, " memory foam") || hasSub(norm, " photographic memory") ||
            hasSub(norm, " aadhaar") || hasSub(norm, " subsidy") ||
            hasSub(norm, " instagram") || hasSub(norm, " wallpaper") ||
            hasSub(norm, " yoga") || hasSub(norm, " power nap") ||
            hasSub(norm, " resorts") || hasSub(norm, " heat press") ||
            hasSub(norm, " pressure cooker") || hasSub(norm, " blood pressure") ||
            hasSub(norm, " peer pressure") || hasSub(norm, " bathroom") ||
            hasSub(norm, " pottery") || hasSub(norm, " trekking") ||
            hasSub(norm, " atomic habits") || hasSub(norm, " fasting") ||
            hasSub(norm, " stretching") || hasSub(norm, " notion templates") ||
            hasSub(norm, " poker ") || hasSub(norm, " archery") ||
            hasSub(norm, " fashion") || hasSub(norm, " ironing") ||
            hasSub(norm, " licence") || hasSub(norm, " rules") ||
            hasSub(norm, " 5v sensor") || hasSub(norm, " 3.3v") ||
            hasSub(norm, "where can i buy") || hasSub(norm, "best online shop") ||
            hasSub(norm, "how to order") || hasSub(norm, "latest review") ||
            hasSub(norm, "cheapest deal") || hasSub(norm, "compare brands") ||
            hasSub(norm, "price of") || hasSub(norm, "live score") ||
            hasSub(norm, "stock price") || hasSub(norm, "share price") ||
            hasSub(norm, "waiting period") || hasSub(norm, "idli batter") ||
            hasSub(norm, "sambar powder") || hasSub(norm, "software engineer") ||
            hasSub(norm, "running shoes") || hasSub(norm, "running track") ||
            hasSub(norm, "bluetooth party") || hasSub(norm, "hair dryer") ||
            hasSub(norm, "club contract") || hasSub(norm, "kalmn") ||
            hasSub(norm, "mitocondria") || hasSub(norm, "mitochondria") ||
            hasSub(norm, "turbochrger") || hasSub(norm, "how it works") ||
            hasSub(norm, "why does") || hasSub(norm, "why ac") ||
            hasSub(norm, "electric vehicle") || hasSub(norm, "boiling point") ||
            hasSub(norm, "normal car battery") || hasSub(norm, "drone battery") ||
            hasSub(norm, "diagnostic trouble") || hasSub(norm, "shunt resistor") ||
            hasSub(norm, "high side current") || hasSub(norm, "mems accelerometer") ||
            hasSub(norm, "bluetooth low energy") || hasSub(norm, "reconstruction error") ||
            hasSub(norm, "slow drift") || hasSub(norm, "latent anomaly") ||
            hasSub(norm, "voltage current resistance") || hasSub(norm, "error detection") ||
            hasSub(norm, "crankshaft position") || hasSub(norm, "maf sensor") ||
            hasSub(norm, "idle air control") || hasSub(norm, "system voltage low") ||
            hasSub(norm, "coolant thermostat below") || hasSub(norm, "sensor fusion") ||
            hasSub(norm, "help with ") || hasSub(norm, "help me ") ||
            hasSub(norm, "ev battery") || hasSub(norm, "battery health soh") ||
            hasSub(norm, "glow plug") || hasSub(norm, "traction control") ||
            hasSub(norm, "cruise control") || hasSub(norm, "tow awd") ||
            hasSub(norm, "turbocharger cooldown") || hasSub(norm, "bad odor") ||
            hasSub(norm, "driver question") || hasSub(norm, "car guide") ||
            hasSub(norm, "what to know about") || hasSub(norm, "driver alert") ||
            hasSub(norm, "highway issue") || hasSub(norm, "car problem") ||
            hasSub(norm, "flip a coin") || hasSub(norm, "toss a coin") ||
            hasSub(norm, "coin flip") || hasSub(norm, "roll a dice") ||
            hasSub(norm, "roll dice") || hasSub(norm, "roll a die") ||
            hasSub(norm, "rock paper") || hasSub(norm, "play rps") ||
            hasSub(norm, "pick a number") || hasSub(norm, "random number") ||
            hasSub(norm, "riddle") || hasSub(norm, "haiku") || hasSub(norm, "write a poem") ||
            hasSub(norm, "roast me") || hasSub(norm, "compliment me") ||
            hasSub(norm, "surprise me") || hasSub(norm, "sing a song") ||
            hasSub(norm, "tell me a story") || hasSub(norm, "give me a quote") ||
            hasSub(norm, "inspire me") || hasSub(norm, "quote of the day") ||
            hasSub(norm, "meaning of life") || hasSub(norm, "i am bored") ||
            hasSub(norm, "im bored") || hasSub(norm, "i am tired") ||
            hasSub(norm, "im tired") || hasSub(norm, "i am stressed") ||
            hasSub(norm, "im stressed") || hasSub(norm, "i am happy") ||
            hasSub(norm, "im happy") || hasSub(norm, "i am sad") ||
            hasSub(norm, "im sad") || hasSub(norm, "wish me luck") ||
            hasSub(norm, "nice to meet") || hasSub(norm, "do you sleep") ||
            hasSub(norm, "do you eat") || hasSub(norm, "do you have feelings") ||
            hasSub(norm, "can you think") || hasSub(norm, "are you real") ||
            hasSub(norm, "where do you live") || hasSub(norm, "you are smart") ||
            hasSub(norm, "you are awesome") || hasSub(norm, "good job") ||
            hasSub(norm, "good afternoon") || hasSub(norm, "hackathon") ||
            hasSub(norm, "another joke") || hasSub(norm, "funny joke") ||
            hasSub(norm, "crack a joke") || hasSub(norm, "teach me something") ||
            hasSub(norm, "say something cool") || hasSub(norm, "what are you doing") ||
            hasSub(norm, "how is your day") || hasSub(norm, "my bad") ||
            strcmp(norm, "haha") == 0 || strcmp(norm, "lol") == 0 || strcmp(norm, "lmao") == 0 ||
            strcmp(norm, "hehe") == 0 || strcmp(norm, "sorry") == 0 || strcmp(norm, "bro") == 0 ||
            strcmp(norm, "yo") == 0 || strcmp(norm, "sup") == 0 || strcmp(norm, "wassup") == 0 ||
            hasSub(norm, "my name is ") || hasSub(norm, "call me ") ||
            hasSub(norm, "what is my name") || hasSub(norm, "who am i") ||
            hasSub(norm, "what did we just talk") || hasSub(norm, "last topic") ||
            strcmp(norm, "another one") == 0 || strcmp(norm, "one more") == 0 ||
            strcmp(norm, "rematch") == 0 || strcmp(norm, "repeat that") == 0 ||
            hasSub(norm, " in binary") || hasSub(norm, " to binary") ||
            hasSub(norm, " in hex") || hasSub(norm, " to hex") ||
            hasSub(norm, "generate a password") || hasSub(norm, "random password") ||
            hasSub(norm, "random pin") || hasSub(norm, "generate pin") ||
            hasSub(norm, "should i ") ||
            (strncmp(norm, "bmi ", 4) == 0) || (strncmp(norm, "split ", 6) == 0) ||
            (strncmp(norm, "morse ", 6) == 0) || (strncmp(norm, "reverse ", 8) == 0) ||
            (strncmp(norm, "compound ", 9) == 0) || hasSub(norm, "palindrome") ||
            hasSub(norm, "what do you know about me") || hasSub(norm, "i live in ") ||
            hasSub(norm, "i am from ") || hasSub(norm, "i like ") || hasSub(norm, "my goal is ") ||
            hasSub(norm, "quiz me") || hasSub(norm, "trivia") ||
            hasSub(norm, "guess the number") || hasSub(norm, "guessing game") ||
            hasSub(norm, "word scramble") || hasSub(norm, "unscramble") ||
            hasSub(norm, "quit game") || hasSub(norm, "stop game") ||
            hasSub(norm, "flex on me") || hasSub(norm, "show off") || hasSub(norm, "impress me") ||
            hasSub(norm, "do something cool") || hasSub(norm, "running on an esp32") ||
            hasSub(norm, "work offline") || hasSub(norm, "chatgpt") || hasSub(norm, "gemini") ||
            hasSub(norm, "debate me") || hasSub(norm, "hot take") ||
            hasSub(norm, "would you rather") || hasSub(norm, "truth or dare") ||
            hasSub(norm, "are we alone") || hasSub(norm, "will ai take over") ||
            hasSub(norm, "will ai replace") || hasSub(norm, "is time travel") ||
            hasSub(norm, "what is consciousness") || hasSub(norm, "what is happiness") ||
            hasSub(norm, "what is love") || hasSub(norm, "free will") ||
            hasSub(norm, "why do we dream") || hasSub(norm, "stop procrastinating") ||
            hasSub(norm, "stop overthinking") || hasSub(norm, "stay motivated") ||
            hasSub(norm, "build confidence") || hasSub(norm, "deal with failure") ||
            hasSub(norm, "failed my exam") || hasSub(norm, "cant focus") ||
            hasSub(norm, "feel anxious") || hasSub(norm, "feel lonely") ||
            hasSub(norm, "hype me up") || hasSub(norm, "pep talk") ||
            hasSub(norm, "calm me down") || hasSub(norm, "interview tomorrow") ||
            hasSub(norm, "hackathon tomorrow") || hasSub(norm, "i love you") ||
            hasSub(norm, "marry me") || hasSub(norm, "explain like im 5") ||
            hasSub(norm, "tell me more") || hasSub(norm, "what else") ||
            strcmp(norm, "wow") == 0 || strcmp(norm, "no way") == 0 ||
            strcmp(norm, "mind blown") == 0 || strcmp(norm, "really") == 0 ||
            strcmp(norm, "crazy") == 0 || strcmp(norm, "interesting") == 0 ||
            strcmp(norm, "cool") == 0 || strcmp(norm, "nice") == 0 ||
            strcmp(norm, "facts") == 0 || strcmp(norm, "true") == 0 ||
            strcmp(norm, "agree") == 0 || strcmp(norm, "next") == 0 ||
            strcmp(norm, "eli5") == 0 || strcmp(norm, "a") == 0 ||
            strcmp(norm, "b") == 0 || strcmp(norm, "c") == 0 || (strncmp(norm, "guess ", 6) == 0);
        if (is_knowledge_lead && !is_live_ecu_metric) {
            return CMD_NANOLM_GENERAL;
        }
    }

    char raw_toks[kMaxTokens][kMaxTokenLen]{};
    char stem_toks[kMaxTokens][kMaxTokenLen]{};
    const size_t n_toks = tokenizeNorm(norm, raw_toks, stem_toks);

    int scores[CMD_COUNT];
    memset(scores, 0, sizeof(scores));

    // Check if the query contains explicit domain/technical terms so greetings
    // inside compound sentences ("hi, what is temp?") yield cleanly to telemetry.
    const bool has_domain_terms =
        hasSub(norm, "temp") || hasSub(norm, "vibrat") || hasSub(norm, "volt") ||
        hasWord(norm, "current") || hasWord(norm, "power") || hasSub(norm, "accel") ||
        hasSub(norm, "anomal") || hasWord(norm, "fault") || hasWord(norm, "error") ||
        hasSub(norm, "wrong") || hasSub(norm, "engine") || hasSub(norm, "battery") ||
        hasSub(norm, "calibrat") || hasSub(norm, "diagnos") || hasWord(norm, "mse") ||
        hasWord(norm, "status") || hasSub(norm, "drive") || hasSub(norm, "report") ||
        hasSub(norm, "car") || hasSub(norm, "sensor") || hasWord(norm, "help");

    // 1. O(1) FNV-1a Hash Inverted Index lookup + Bounded Damerau-Levenshtein Fuzzy Fallback
    for (size_t t = 0U; t < n_toks; ++t) {
        bool matched_exact = false;
        const char* candidates[2] = { raw_toks[t], stem_toks[t] };
        const uint8_t c_count = (strcmp(raw_toks[t], stem_toks[t]) == 0) ? 1U : 2U;

        for (uint8_t c = 0U; c < c_count; ++c) {
            const uint32_t h = fnv1a32(candidates[c]);
            size_t slot = static_cast<size_t>(h & (kHashTableSize - 1U));
            while (g_hash_table[slot] != kHashEmpty) {
                const LexiconEntry& e = kLexicon[g_hash_table[slot]];
                if (e.hash == h && strcmp(candidates[c], e.stem) == 0) {
                    const bool is_conv = (e.flags & LEX_CONVERSATIONAL) != 0U;
                    if (!is_conv || (!has_domain_terms && n_toks <= 4U)) {
                        scores[e.cmd] += static_cast<int>(e.weight);
                    }
                    matched_exact = true;
                }
                slot = (slot + 1U) & (kHashTableSize - 1U);
            }
        }

        // Typo tolerance: strict 1-edit Damerau-Levenshtein on unmatched words >= 6 chars
        // (avoids false ECU hijacks like poker->power, rules->rul, tanks->thanks, mode->model)
        const size_t rlen = strlen(raw_toks[t]);
        if (!matched_exact && rlen >= 6U) {
            const uint8_t max_ed = 1U;
            uint8_t best_ed = max_ed + 1U;
            size_t  best_idx = kLexiconCount;
            for (size_t k = 0U; k < kLexiconCount; ++k) {
                if ((kLexicon[k].flags & LEX_ALLOW_FUZZY) == 0U) continue;
                const uint8_t ed = damerauBounded(stem_toks[t], kLexicon[k].stem, max_ed);
                if (ed <= max_ed && ed < best_ed) {
                    best_ed = ed;
                    best_idx = k;
                }
            }
            if (best_idx < kLexiconCount) {
                const LexiconEntry& e = kLexicon[best_idx];
                const bool is_conv = (e.flags & LEX_CONVERSATIONAL) != 0U;
                if (!is_conv || !has_domain_terms) {
                    scores[e.cmd] += (static_cast<int>(e.weight) * 7) / 10;
                }
            }
        }
    }

    // --- Sensor Readings ---
    if (hasWord(norm, "temp") || hasSub(norm, "temperat") || hasWord(norm, "hot") || hasWord(norm, "heat") ||
        hasSub(norm, "thermocouple") || hasSub(norm, "thermal") || hasSub(norm, "celsius")) {
        scores[CMD_GET_TEMPERATURE] += 10;
    }

    if (hasSub(norm, "vibrat") || hasSub(norm, "shake") || hasSub(norm, "accel") ||
        hasWord(norm, "mpu") || hasWord(norm, "mpu6050") || hasWord(norm, "imu") ||
        hasWord(norm, "rms")) {
        scores[CMD_GET_VIBRATION] += 10;
    }

    // Accel mag is specifically requested
    if ((hasSub(norm, "accel") && hasSub(norm, "mag")) ||
        hasSub(norm, "acceleration magnitude") || hasSub(norm, "total accel")) {
        scores[CMD_GET_ACCEL_MAG] += 15;
    }

    if (hasSub(norm, "volt") || hasWord(norm, "battery") || hasWord(norm, "batt") ||
        hasWord(norm, "lipo")) {
        scores[CMD_GET_VOLTAGE] += 10;
    }

    // Power before current to avoid "power" matching current draw
    if (hasWord(norm, "power") || hasWord(norm, "watt") || hasWord(norm, "watts") ||
        hasWord(norm, "pw") || hasSub(norm, "power consumption")) {
        scores[CMD_GET_POWER] += 14;
    }

    const bool has_amp_word = hasWord(norm, "amp") || hasWord(norm, "amps");
    const bool current_modifier_only =
        hasSub(norm, "temp") || hasSub(norm, "vibrat") || hasSub(norm, "volt") ||
        hasSub(norm, "anomal") || hasSub(norm, "fault") || hasSub(norm, "diagnos") ||
        hasSub(norm, "threshold") || hasWord(norm, "status") || hasWord(norm, "score") ||
        hasWord(norm, "mse") || hasWord(norm, "uptime") || hasWord(norm, "model") ||
        hasWord(norm, "ble") || hasWord(norm, "event") || hasWord(norm, "history") ||
        hasWord(norm, "trend") || hasWord(norm, "confidence") || hasWord(norm, "grade");

    if (hasWord(norm, "current") || has_amp_word || hasWord(norm, "draw") ||
        hasWord(norm, "consumption") || hasWord(norm, "ina219")) {
        if (!current_modifier_only) scores[CMD_GET_CURRENT] += 10;
        if (has_amp_word || hasWord(norm, "draw")) scores[CMD_GET_CURRENT] += 12;
    }

    // --- AI & Anomaly ---
    if (hasSub(norm, "threshold") || hasWord(norm, "cutoff") || hasSub(norm, "mse limit")) {
        scores[CMD_GET_THRESHOLD] += 16;
    }

    if (hasWord(norm, "mse") || hasWord(norm, "score") || hasSub(norm, "reconstruct") ||
        hasSub(norm, "classification") || hasSub(norm, "inference")) {
        scores[CMD_GET_AI_STATUS] += 11;
    }

    // Confidence
    if (hasSub(norm, "confidence") || hasSub(norm, "certain") || hasSub(norm, "sure") ||
        hasSub(norm, "how confident") || hasSub(norm, "how sure")) {
        scores[CMD_GET_CONFIDENCE] += 18;
    }

    // Severity
    if (hasWord(norm, "severity") || hasSub(norm, "severity score") ||
        hasSub(norm, "how serious") || hasSub(norm, "how bad") || hasSub(norm, "how severe")) {
        scores[CMD_GET_SEVERITY] += 18;
    }

    // Grade
    if (hasWord(norm, "grade") || hasSub(norm, "anomaly grade") ||
        hasSub(norm, "anomaly level") || hasSub(norm, "risk level")) {
        scores[CMD_GET_GRADE] += 18;
    }

    // Trend
    if (hasWord(norm, "trend") || hasSub(norm, "getting worse") ||
        hasSub(norm, "rate of change") ||
        ((hasSub(norm, "rising") || hasSub(norm, "increasing") || hasSub(norm, "drifting")) &&
         (hasWord(norm, "mse") || hasSub(norm, "temp") || hasSub(norm, "volt") || hasWord(norm, "car")))) {
        scores[CMD_GET_TREND] += 18;
    }

    // Feature errors / contributions
    if ((hasSub(norm, "feature") || hasSub(norm, "contribut") || hasSub(norm, "breakdown")) &&
        (hasSub(norm, "error") || hasSub(norm, "fault") || hasSub(norm, "anomal") ||
         hasSub(norm, "which sensor") || hasSub(norm, "cause"))) {
        scores[CMD_GET_FEATURE_ERRORS] += 20;
    }

    // Out of range
    if (hasSub(norm, "out of range") || hasSub(norm, "out of bounds") ||
        hasSub(norm, "outside") || (hasSub(norm, "range") && hasSub(norm, "sensor"))) {
        scores[CMD_GET_OUT_OF_RANGE] += 18;
    }

    // Explain anomaly
    if ((hasWord(norm, "why") || hasSub(norm, "explain") || hasWord(norm, "reason") ||
         hasWord(norm, "cause") || hasSub(norm, "what caused")) &&
        (hasSub(norm, "anomal") || hasWord(norm, "alert") || hasWord(norm, "problem") ||
         hasWord(norm, "fault") || hasWord(norm, "warning") || hasWord(norm, "detect"))) {
        scores[CMD_EXPLAIN_LAST_ANOMALY] += 20;
    }

    // Anomaly count
    if ((hasSub(norm, "how many") || hasWord(norm, "count") || hasWord(norm, "total") ||
         hasWord(norm, "number")) &&
        (hasSub(norm, "anomal") || hasWord(norm, "alert") || hasWord(norm, "problem"))) {
        scores[CMD_GET_ANOMALY_COUNT] += 18;
    }

    // Last anomaly
    if ((hasWord(norm, "last") || hasWord(norm, "latest") || hasWord(norm, "previous") ||
         hasWord(norm, "recent")) &&
        (hasSub(norm, "anomal") || hasWord(norm, "problem") || hasWord(norm, "alert") ||
         hasWord(norm, "issue"))) {
        scores[CMD_GET_LAST_ANOMALY] += 15;
    }

    // Event history
    if (hasWord(norm, "event") || hasWord(norm, "events") || hasWord(norm, "history") ||
        hasWord(norm, "log") || hasWord(norm, "logs") || hasSub(norm, "black box") ||
        hasSub(norm, "blackbox")) {
        scores[CMD_GET_RECENT_EVENTS] += 13;
        if (hasWord(norm, "recent") || hasWord(norm, "latest") || hasWord(norm, "last")) {
            scores[CMD_GET_RECENT_EVENTS] += 4;
        }
    }

    // Sensor health
    if (hasSub(norm, "sensor") || hasSub(norm, "hardware") || hasSub(norm, "disconnect") ||
        hasSub(norm, "failure") || hasSub(norm, "fault")) {
        if (hasWord(norm, "working") || hasWord(norm, "health") || hasWord(norm, "ok") ||
            hasWord(norm, "connected") || hasSub(norm, "sensor")) {
            scores[CMD_GET_SENSOR_HEALTH] += 14;
        }
    }

    // Uptime
    if (hasWord(norm, "uptime") || hasSub(norm, "how long") || hasSub(norm, "running") ||
        hasSub(norm, "boot time") || hasSub(norm, "active time")) {
        scores[CMD_GET_UPTIME] += 15;
    }

    // Boot count
    if ((hasSub(norm, "boot") && (hasWord(norm, "count") || hasWord(norm, "number") ||
         hasWord(norm, "times") || hasWord(norm, "how many"))) ||
        hasSub(norm, "how many times started") || hasSub(norm, "restart")) {
        scores[CMD_GET_BOOT_COUNT] += 16;
    }

    // BLE (do not hijack definitional questions like 'what is ble' / 'what is bluetooth')
    const bool is_def_query = hasSub(norm, "what is ") || hasSub(norm, "what are ") ||
                              hasSub(norm, "explain ") || hasSub(norm, "define ") ||
                              hasSub(norm, "how does ");
    if (hasWord(norm, "ble") || hasSub(norm, "bluetooth")) {
        if (is_def_query && !hasWord(norm, "status") && !hasSub(norm, "connect") && !hasWord(norm, "my")) {
            scores[CMD_GET_BLE_STATUS] = 0;
        } else {
            scores[CMD_GET_BLE_STATUS] += 16;
        }
    }

    // Model (do not hijack general ML questions like 'what is a neural network')
    if (hasSub(norm, "tinyml") || hasSub(norm, "tflite") || hasWord(norm, "arena") ||
        hasSub(norm, "model status") || hasSub(norm, "your model") || hasSub(norm, "which model")) {
        scores[CMD_GET_MODEL_STATUS] += 16;
    }

    // Diagnostics
    if (hasSub(norm, "diagnos") || hasSub(norm, "self test") || hasSub(norm, "selftest") ||
        hasSub(norm, "system check") || hasSub(norm, "health check")) {
        scores[CMD_RUN_DIAGNOSTICS] += 18;
    }

    // Status / overview
    if (hasWord(norm, "safe") || hasWord(norm, "normal") || hasWord(norm, "normally") ||
        hasWord(norm, "status") || hasWord(norm, "ok") || hasWord(norm, "okay") ||
        hasWord(norm, "overview") || hasWord(norm, "summary")) {
        scores[CMD_GET_STATUS] += 9;
        if (hasWord(norm, "safe") || hasWord(norm, "normally") || hasWord(norm, "status")) {
            scores[CMD_GET_STATUS] += 4;
        }
    }

    // Calibration
    if (hasSub(norm, "calibrat")) {
        if (hasWord(norm, "start") || hasWord(norm, "begin") || hasWord(norm, "run") ||
            hasWord(norm, "do") || hasSub(norm, "start calibr")) {
            scores[CMD_START_CALIBRATION] += 22;
        } else if (hasWord(norm, "abort") || hasWord(norm, "stop") || hasWord(norm, "cancel")) {
            scores[CMD_ABORT_CALIBRATION] += 22;
        } else {
            scores[CMD_GET_CALIBRATION_STATUS] += 18;
        }
    }

    // Help
    if ((hasWord(norm, "help") && n_toks <= 3U) || hasWord(norm, "commands") || hasSub(norm, "what can you") ||
        hasSub(norm, "what do you know")) {
        scores[CMD_HELP] += 12;
    }

    // =========================================================
    // CAR-DOMAIN KEYWORD SCORING
    // =========================================================

    // "Is it safe to drive?" / "can I drive?" / "is it ok to drive?"
    if ((hasWord(norm, "safe") || hasWord(norm, "okay") || hasWord(norm, "ok") ||
         hasSub(norm, "can i") || hasSub(norm, "should i")) &&
        (hasWord(norm, "drive") || hasWord(norm, "driving") || hasWord(norm, "go") ||
         hasSub(norm, "on road") || hasSub(norm, "continue"))) {
        scores[CMD_CAR_IS_IT_SAFE_TO_DRIVE] += 25;
    }

    // "What is wrong?" / "what's the problem?" / "what error?" / "what's giving error?"
    if ((hasWord(norm, "what") || hasSub(norm, "whats")) &&
        (hasWord(norm, "wrong") || hasWord(norm, "error") || hasWord(norm, "problem") ||
         hasWord(norm, "issue") || hasWord(norm, "broken") || hasSub(norm, "giving error") ||
         hasWord(norm, "fault") || hasSub(norm, "not right") || hasSub(norm, "going on"))) {
        scores[CMD_CAR_WHAT_IS_WRONG] += 25;
    }
    // Also match "find the error", "detect the problem"
    if ((hasSub(norm, "find") || hasSub(norm, "detect") || hasSub(norm, "identify") ||
         hasSub(norm, "tell me") || hasSub(norm, "show me")) &&
        (hasWord(norm, "error") || hasWord(norm, "fault") || hasWord(norm, "problem") ||
         hasWord(norm, "issue"))) {
        scores[CMD_CAR_WHAT_IS_WRONG] += 20;
    }

    // "How to fix?" / "how can I fix?" / "repair?" / "solve?" / "what should I do?"
    if ((hasWord(norm, "how") || hasWord(norm, "fix") || hasSub(norm, "repair") ||
         hasSub(norm, "solve") || hasSub(norm, "resolve") || hasSub(norm, "correct") ||
         hasSub(norm, "what should i do") || hasSub(norm, "what to do") ||
         hasSub(norm, "how do i") || hasSub(norm, "how can i")) &&
        (hasWord(norm, "fix") || hasSub(norm, "repair") || hasSub(norm, "solve") ||
         hasWord(norm, "this") || hasWord(norm, "it") || hasWord(norm, "problem") ||
         hasWord(norm, "error") || hasWord(norm, "issue") || hasWord(norm, "fault"))) {
        scores[CMD_CAR_HOW_TO_FIX] += 24;
    }

    // Check Engine Light questions route to NanoLM OBD-II manual instead of engine temp
    if (hasSub(norm, "check engine light") || hasSub(norm, "blinking check engine")) {
        return CMD_NANOLM_GENERAL;
    }

    // "Engine temperature" / "overheating" / "coolant" / "my car is hot"
    if (hasSub(norm, "engine") || hasSub(norm, "coolant") || hasSub(norm, "overheat") ||
        hasSub(norm, "radiator") || (hasWord(norm, "car") && hasWord(norm, "hot")) ||
        hasSub(norm, "engine temp") || hasSub(norm, "engine heat")) {
        scores[CMD_CAR_ENGINE_TEMP] += 22;
    }

    // "Battery" / "12v" / "dead battery" / "battery low" / "won't start"
    const bool is_eng_calc = hasSub(norm, "ohms") || hasSub(norm, "ohm") ||
                             hasSub(norm, "led resistor") || hasSub(norm, "battery life") ||
                             hasSub(norm, "battery runtime") || hasSub(norm, "mah") || hasSub(norm, "hex ") || hasSub(norm, "quad ") || hasSub(norm, "subnet ") || hasSub(norm, "matrix ") || hasSub(norm, "20q") || hasSub(norm, "math blitz") || hasSub(norm, "roast me") || hasSub(norm, "shower thought") || hasSub(norm, "mode hacker") || hasSub(norm, "mode mentor") || hasSub(norm, "mode funny");
    if (is_eng_calc) { scores[CMD_GET_VOLTAGE] = 0; scores[CMD_CAR_BATTERY] = 0; scores[CMD_GET_CURRENT] = 0; scores[CMD_GREETING] = 0; }
    if (!is_eng_calc && (hasSub(norm, "battery") || hasSub(norm, "12v") || hasSub(norm, "12 v") ||
        hasSub(norm, "batt") || hasSub(norm, "won t start") || hasSub(norm, "wont start") ||
        hasSub(norm, "dead battery") || hasSub(norm, "battery low") ||
        (hasWord(norm, "car") && hasSub(norm, "volt")))) {
        scores[CMD_CAR_BATTERY] += 22;
    }

    // "Vibration" / "shaking" / "rough" / "rattling" / "bumpy"
    if ((hasSub(norm, "vibrat") || hasSub(norm, "shak") || hasSub(norm, "rough") ||
         hasSub(norm, "rattl") || hasSub(norm, "bumpy") || hasSub(norm, "judder") ||
         hasSub(norm, "steering wheel") || hasSub(norm, "wheel vibrat")) &&
        (hasWord(norm, "car") || hasWord(norm, "engine") || hasWord(norm, "wheel") ||
         hasWord(norm, "drive") || hasWord(norm, "vehicle") || hasWord(norm, "ride") ||
         hasWord(norm, "road"))) {
        scores[CMD_CAR_VIBRATION] += 22;
    }
    // Plain "why is it vibrating" / "vibration problem"
    if (hasSub(norm, "vibrat") &&
        (hasWord(norm, "why") || hasWord(norm, "cause") || hasWord(norm, "problem") ||
         hasWord(norm, "issue"))) {
        scores[CMD_CAR_VIBRATION] += 15;
    }

    // "Electrical" / "alternator" / "charging" / "power problem"
    if (hasSub(norm, "electric") || hasSub(norm, "alternator") ||
        hasWord(norm, "charging") || hasWord(norm, "charger") || hasWord(norm, "charge") ||
        hasSub(norm, "fuse") || hasSub(norm, "short circuit") || hasSub(norm, "wiring") ||
        (hasWord(norm, "power") && hasWord(norm, "car")) ||
        (hasSub(norm, "current") && hasWord(norm, "car"))) {
        scores[CMD_CAR_ELECTRICAL] += 22;
    }

    // "Fault history" / "past errors" / "previous faults" / "event log" (car context)
    if ((hasSub(norm, "fault") || hasSub(norm, "error") || hasSub(norm, "past") ||
         hasSub(norm, "previous") || hasSub(norm, "history") || hasSub(norm, "log")) &&
        (hasWord(norm, "car") || hasSub(norm, "fault history") || hasSub(norm, "past errors") ||
         hasSub(norm, "past fault") || hasSub(norm, "error log") || hasSub(norm, "dtc") ||
         hasSub(norm, "trouble code"))) {
        scores[CMD_CAR_FAULT_HISTORY] += 22;
    }

    // "How urgent?" / "should I stop?" / "is it serious?" / "do I need to pull over?"
    if (hasSub(norm, "urgent") || hasSub(norm, "pull over") || hasSub(norm, "stop now") ||
        hasSub(norm, "stop immediately") || hasSub(norm, "how serious") ||
        hasSub(norm, "do i need to stop") || hasSub(norm, "should i stop") ||
        hasSub(norm, "how dangerous") || hasSub(norm, "how critical") ||
        hasSub(norm, "need to stop") || hasSub(norm, "keep driving")) {
        scores[CMD_CAR_URGENCY] += 24;
    }

    // "Full car report" / "give me a report" / "car summary" / "vehicle report"
    if ((hasSub(norm, "full") || hasSub(norm, "complete") || hasSub(norm, "all") ||
         hasSub(norm, "vehicle") || hasWord(norm, "car") || hasSub(norm, "give me")) &&
        (hasSub(norm, "report") || hasSub(norm, "summary") || hasSub(norm, "overview") ||
         hasSub(norm, "checkup") || hasSub(norm, "check up") || hasSub(norm, "inspection"))) {
        scores[CMD_CAR_FULL_REPORT] += 24;
    }

    // "Watchdog status" / "is AI healthy?" / "ai watchdog"
    if (hasSub(norm, "watchdog") || hasSub(norm, "ai health") || hasSub(norm, "ai healthy") ||
        (hasSub(norm, "ai") && (hasSub(norm, "fault") || hasSub(norm, "stuck") || hasSub(norm, "frozen")))) {
        scores[CMD_GET_WATCHDOG_STATUS] += 22;
    }

    // "Sensor fusion" / "compound fault" / "combined fault" / "multiple sensors"
    if (hasSub(norm, "fusion") || (hasSub(norm, "compound") && !hasSub(norm, "interest")) || hasSub(norm, "combined fault") ||
        hasSub(norm, "multiple sensor") || hasSub(norm, "coupling") ||
        (hasSub(norm, "temp") && hasSub(norm, "vibrat") && hasSub(norm, "togeth")) ||
        (hasSub(norm, "battery") && hasSub(norm, "current") && hasSub(norm, "togeth"))) {
        scores[CMD_GET_FUSION_STATE] += 22;
    }

    // =========================================================
    // CONVERSATIONAL & GENERAL AI EXPLAINABILITY SCORING
    // =========================================================

    // "Good morning / afternoon / evening"
    if (hasSub(norm, "good morning") || hasSub(norm, "good afternoon") ||
        hasSub(norm, "good evening") || hasSub(norm, "anyone there")) {
        if (!has_domain_terms) scores[CMD_GREETING] += 24;
    }

    // "How are you?" / "What's up?" / "How's it going?"
    if (hasSub(norm, "how are you") || hasSub(norm, "how r u") ||
        hasSub(norm, "how is it going") || hasSub(norm, "hows it going") ||
        hasSub(norm, "what s up") || hasSub(norm, "whats up") ||
        hasWord(norm, "sup") || (hasWord(norm, "all") && hasWord(norm, "good") && !has_domain_terms)) {
        scores[CMD_HOW_ARE_YOU] += 25;
    }

    // "Who are you?" / "What are you?" / "Your name?"
    if (hasSub(norm, "who are you") || hasSub(norm, "what are you") ||
        hasSub(norm, "your name") || hasSub(norm, "about you") ||
        hasSub(norm, "are you ai") || hasSub(norm, "are you an ai") ||
        hasSub(norm, "are you chatgpt") || hasSub(norm, "who made you") ||
        hasSub(norm, "who built you") || hasSub(norm, "who created you") ||
        hasSub(norm, "introduce yourself")) {
        scores[CMD_IDENTITY] += 26;
    }

    // "What can you do?" / "What all can you do?" / "List features"
    if (hasSub(norm, "what can you do") || hasSub(norm, "what all can you") ||
        hasSub(norm, "what all it can") || hasSub(norm, "what can you") ||
        hasSub(norm, "what you can do") || hasSub(norm, "what do you do") ||
        hasSub(norm, "what do you know") || hasSub(norm, "what you know") ||
        hasSub(norm, "your capabilities") || hasSub(norm, "all capabilities") ||
        hasSub(norm, "show capabilities") || hasSub(norm, "list features") ||
        hasSub(norm, "what features") || hasSub(norm, "your features") ||
        hasSub(norm, "show features") || hasSub(norm, "capable of")) {
        scores[CMD_AI_CAPABILITIES] += 36;
    }

    // "How do you work?" / "What is MSE / CUSUM / TinyOL / autoencoder?"
    if (hasSub(norm, "how do you work") || hasSub(norm, "how does ai") ||
        hasSub(norm, "how does it work") || hasSub(norm, "explain ai") ||
        hasSub(norm, "what is mse") || hasSub(norm, "what is threshold") ||
        hasSub(norm, "what is cusum") || hasSub(norm, "what is tinyol") ||
        hasSub(norm, "what is autoencoder") || hasSub(norm, "explain mse")) {
        scores[CMD_EXPLAIN_AI_CONCEPTS] += 28;
    }

    // "Thank you" / "Ok got it" / "Understood"
    if (hasSub(norm, "thank you") || hasWord(norm, "understood") ||
        hasSub(norm, "got it") || (!has_domain_terms && hasWord(norm, "ok"))) {
        scores[CMD_THANKS] += 22;
    }

    // "Good night" / "See you"
    if (hasSub(norm, "good night") || hasSub(norm, "see you") ||
        (!has_domain_terms && hasWord(norm, "later"))) {
        scores[CMD_GOODBYE] += 22;
    }

    // General vehicle check: "how is my car?", "is everything ok?", "anything wrong?"
    if (hasSub(norm, "how is my car") || hasSub(norm, "how is the car") ||
        hasSub(norm, "hows the car") || hasSub(norm, "is everything fine") ||
        hasSub(norm, "is everything ok") || hasSub(norm, "everything okay") ||
        hasSub(norm, "are things normal") || hasSub(norm, "anything wrong") ||
        hasSub(norm, "any problem") || hasSub(norm, "check car") ||
        hasSub(norm, "check my car")) {
        scores[CMD_CAR_GENERAL_CHECK] += 26;
    }

    // Kalman Prognostics / RUL / TTF
    if (hasSub(norm, "how long") && (hasSub(norm, "overheat") || hasSub(norm, "fail") ||
        hasSub(norm, "die") || hasSub(norm, "left") || hasSub(norm, "until"))) {
        scores[CMD_GET_PROGNOSIS] += 48;
    }
    if (hasSub(norm, "will it overheat") || hasSub(norm, "time to fault") ||
        hasSub(norm, "time to failure") || hasSub(norm, "remaining life")) {
        scores[CMD_GET_PROGNOSIS] += 48;
    }

    // Classifier & Ensemble
    if (hasSub(norm, "which fault") || hasSub(norm, "what fault") ||
        hasSub(norm, "fault class") || hasSub(norm, "ai ensemble") ||
        hasSub(norm, "latent")) {
        scores[CMD_GET_CLASSIFIER] += 24;
    }

    // Chip Memory / Flash / SRAM left
    if (hasSub(norm, "space left") || hasSub(norm, "storage left") ||
        hasSub(norm, "how much storage") || hasSub(norm, "how much flash") ||
        hasSub(norm, "how much memory") || hasSub(norm, "chip space")) {
        scores[CMD_GET_MEMORY_INFO] += 28;
    }

    // ---------------------------------------------------------
    // Circular Ring-Buffer Context Resolution for Short Follow-ups
    // ---------------------------------------------------------
    if (n_toks <= 2U || hasSub(norm, "tell me more") || hasSub(norm, "more detail")) {
        const DialogTurn prev = getLastDialogTurn();
        if (n_toks <= 2U && (hasWord(norm, "why") || hasWord(norm, "reason") || hasWord(norm, "explain"))) {
            if (prev.topic == TOPIC_TEMP)      scores[CMD_CAR_ENGINE_TEMP] += 20;
            else if (prev.topic == TOPIC_VIB)  scores[CMD_CAR_VIBRATION]   += 20;
            else if (prev.topic == TOPIC_VOLT) scores[CMD_CAR_BATTERY]     += 20;
            else if (prev.topic == TOPIC_CURR) scores[CMD_CAR_ELECTRICAL]  += 20;
            else                               scores[CMD_EXPLAIN_LAST_ANOMALY] += 20;
        } else if (hasWord(norm, "fix") || hasWord(norm, "how") || hasWord(norm, "solve")) {
            scores[CMD_CAR_HOW_TO_FIX] += 18;
        } else if (hasWord(norm, "more") || hasWord(norm, "detail") || hasWord(norm, "details") ||
                   hasWord(norm, "elaborate") || hasSub(norm, "tell me more")) {
            if (prev.topic == TOPIC_AI)        scores[CMD_GET_FEATURE_ERRORS] += 22;
            else if (prev.topic != TOPIC_NONE) scores[CMD_CAR_FULL_REPORT]    += 22;
        } else if (hasWord(norm, "serious") || hasWord(norm, "bad") || hasWord(norm, "dangerous")) {
            scores[CMD_CAR_URGENCY] += 20;
        }
    }

    // v15.0 Conversational Lead-In Guard:
    // Prevent "hey bro tbh will ai replace programmers?" from being hijacked by CMD_GREETING!
    if (hasSub(norm, "tell me")) {
        scores[CMD_THANKS] = 0;
    }
    if (n_toks >= 4U && !hasSub(norm, "good morning") && !hasSub(norm, "good afternoon") &&
        !hasSub(norm, "good evening") && !hasSub(norm, "anyone there")) {
        scores[CMD_GREETING] = 0;
    }

    AssistantCommand best_cmd = CMD_UNKNOWN;
    int best_score = 0;
    for (int c = 1; c < static_cast<int>(CMD_COUNT); ++c) {
        if (scores[c] > best_score) {
            best_score = scores[c];
            best_cmd   = static_cast<AssistantCommand>(c);
        }
    }

    return (best_score >= 9) ? best_cmd : CMD_UNKNOWN;
}

// ============================================================================
// QUESTION HANDLER
// ============================================================================

void assistantHandleQuestion(const char* raw_question,
                              bool ble_connected,
                              bool ble_advertising,
                              AssistantResponse* out_response) {
    if (!out_response) return;
    memset(out_response, 0, sizeof(AssistantResponse));

    const uint32_t t0_us   = micros();
    const AssistantCommand cmd = assistantParseCommand(raw_question);
    const uint32_t parse_us    = static_cast<uint32_t>(micros() - t0_us);

    g_last_parse_time_us        = parse_us;
    out_response->command       = cmd;
    out_response->parse_time_us = parse_us;
    out_response->valid         = true;
    pushDialogTurn(cmd);

    const BlackBoxState&     st    = blackboxGetState();
    const SensorSnapshot&    snap  = st.latest_sensors;
    const AiInferenceResult& ai    = st.latest_ai;
    const AiModelInfo&       model = aiInferenceGetModelInfo();
    const TrendReport&       trend = aiTrendGetLastReport();
    const char* mode_tag           = snap.simulated_mode ? " (sim)" : "";

    char* ans       = out_response->answer;
    const size_t cap = sizeof(out_response->answer);

    switch (cmd) {

        case CMD_GET_TEMPERATURE: {
            if (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) {
                snprintf(ans, cap, "Temperature: %.1f C%s. Rate: %+.2f C/s.",
                         snap.temperature_c, mode_tag, snap.temp_rate_c_s);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Temperature unavailable (%s).",
                         sensorErrorToString(snap.temp_err));
            }
            break;
        }

        case CMD_GET_VIBRATION: {
            if (snap.valid_flags & SENSOR_FLAG_VIB_VALID) {
                snprintf(ans, cap, "Vibration: %.3f g RMS, accel mag %.3f g%s.",
                         snap.vibration_g, snap.accel_mag_g, mode_tag);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Vibration unavailable (%s).",
                         sensorErrorToString(snap.vib_err));
            }
            break;
        }

        case CMD_GET_ACCEL_MAG: {
            if (snap.valid_flags & SENSOR_FLAG_ACCEL_VALID) {
                snprintf(ans, cap, "Acceleration magnitude: %.3f g (norm: %.4f)%s.",
                         snap.accel_mag_g,
                         ai.valid ? ai.input_norm[2] : NAN,
                         mode_tag);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Accel magnitude unavailable (%s).",
                         sensorErrorToString(snap.accel_err));
            }
            break;
        }

        case CMD_GET_VOLTAGE: {
            if (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) {
                snprintf(ans, cap, "Voltage: %.2f V (rate: %+.3f V/s)%s.",
                         snap.voltage_v, snap.volt_rate_v_s, mode_tag);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Voltage unavailable (%s).",
                         sensorErrorToString(snap.volt_err));
            }
            break;
        }

        case CMD_GET_CURRENT: {
            if (snap.valid_flags & SENSOR_FLAG_CURR_VALID) {
                snprintf(ans, cap, "Current: %.2f A%s.", snap.current_a, mode_tag);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Current unavailable (%s).",
                         sensorErrorToString(snap.curr_err));
            }
            break;
        }

        case CMD_GET_POWER: {
            const bool pwr_ok = (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) &&
                                (snap.valid_flags & SENSOR_FLAG_CURR_VALID);
            if (pwr_ok) {
                snprintf(ans, cap, "Power: %.2f W (%.2f V x %.2f A)%s.",
                         snap.power_w, snap.voltage_v, snap.current_a, mode_tag);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Power unavailable (voltage=%s, current=%s).",
                         sensorErrorToString(snap.volt_err),
                         sensorErrorToString(snap.curr_err));
            }
            break;
        }

        case CMD_GET_STATUS: {
            char t_str[12], vb_str[12], v_str[12], a_str[12], mse_str[16];
            formatFloatOrNA(snap.temperature_c, (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) != 0, 1, t_str, sizeof(t_str));
            formatFloatOrNA(snap.vibration_g,   (snap.valid_flags & SENSOR_FLAG_VIB_VALID)  != 0, 3, vb_str, sizeof(vb_str));
            formatFloatOrNA(snap.voltage_v,     (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) != 0, 2, v_str, sizeof(v_str));
            formatFloatOrNA(snap.current_a,     (snap.valid_flags & SENSOR_FLAG_CURR_VALID) != 0, 2, a_str, sizeof(a_str));
            formatFloatOrNA(ai.mse, ai.valid, 6, mse_str, sizeof(mse_str));

            if (st.operating_status == SYS_STATUS_NORMAL) {
                snprintf(ans, cap,
                         "NORMAL%s. T=%sC Vib=%sg V=%sV I=%sA MSE=%s (thr=%.6f). Grade=%s Conf=%.2f.",
                         mode_tag, t_str, vb_str, v_str, a_str, mse_str,
                         st.frozen_threshold,
                         aiGradeToString(ai.grade), ai.confidence);
            } else if (st.operating_status == SYS_STATUS_ANOMALY ||
                       st.operating_status == SYS_STATUS_ANOMALY_RISING ||
                       st.operating_status == SYS_STATUS_ANOMALY_PENDING) {
                snprintf(ans, cap,
                         "%s%s. T=%sC Vib=%sg V=%sV I=%sA MSE=%s (%.2fx thr). Grade=%s Score=%.1f/10. Primary=%s. %s",
                         blackboxSystemStatusToString(st.operating_status),
                         mode_tag, t_str, vb_str, v_str, a_str, mse_str,
                         ai.mse_ratio,
                         aiGradeToString(ai.grade), ai.severity_score,
                         aiFeatureIndexToName(ai.primary_error_feature),
                         aiGradeToAction(ai.grade));
            } else {
                snprintf(ans, cap,
                         "%s%s. T=%sC Vib=%sg V=%sV I=%sA. Monitoring interrupted.",
                         blackboxSystemStatusToString(st.operating_status),
                         mode_tag, t_str, vb_str, v_str, a_str);
            }
            break;
        }

        case CMD_GET_AI_STATUS: {
            if (!model.initialized) {
                out_response->valid = false;
                snprintf(ans, cap, "AI not initialized (%s).", aiInitErrorToString(model.init_error));
            } else if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap, "AI: %s — inference skipped or failed.",
                         aiClassificationToString(ai.classification));
            } else {
                snprintf(ans, cap,
                         "AI: %s | Alert: %s | MSE=%.6f (%.2fx) | Grade=%s | Conf=%.2f | Score=%.1f/10 | Inf=%lu us.",
                         aiClassificationToString(ai.classification),
                         aiAlertStateToString(ai.alert_state),
                         ai.mse, ai.mse_ratio,
                         aiGradeToString(ai.grade),
                         ai.confidence,
                         ai.severity_score,
                         static_cast<unsigned long>(ai.inference_time_us));
            }
            break;
        }

        case CMD_GET_THRESHOLD: {
            snprintf(ans, cap, "Anomaly threshold: %.6f (%s). Range: [%.6f, %.6f].",
                     st.frozen_threshold,
                     st.threshold_from_nvs ? "from NVS calibration" : "default compile-time",
                     AI_ANOMALY_THRESHOLD_MIN,
                     AI_ANOMALY_THRESHOLD_MAX);
            break;
        }

        case CMD_GET_CONFIDENCE: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap, "No valid inference result — confidence unavailable.");
            } else {
                snprintf(ans, cap,
                         "AI confidence: %.2f (%.0f%%). %s Classification: %s.",
                         ai.confidence, ai.confidence * 100.0f,
                         ai.raw_anomaly ? "Anomaly confidence." : "Normal confidence.",
                         aiClassificationToString(ai.classification));
            }
            break;
        }

        case CMD_GET_SEVERITY: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap, "No valid inference result — severity unavailable.");
            } else {
                snprintf(ans, cap,
                         "Severity: %.1f/10 (grade: %s, MSE ratio: %.2fx). %s",
                         ai.severity_score,
                         aiGradeToString(ai.grade),
                         ai.mse_ratio,
                         aiGradeToAction(ai.grade));
            }
            break;
        }

        case CMD_GET_GRADE: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap, "No valid inference result — grade unavailable.");
            } else {
                snprintf(ans, cap,
                         "Anomaly grade: %s (MSE=%.6f, %.2fx threshold). %s",
                         aiGradeToString(ai.grade),
                         ai.mse, ai.mse_ratio,
                         aiGradeToAction(ai.grade));
            }
            break;
        }

        case CMD_GET_TREND: {
            const char* trend_str = aiTrendToString(trend.direction);
            snprintf(ans, cap,
                     "MSE trend: %s (slope=%.5f/step, var=%.6f, window=%u). "
                     "ROC spike: %s (last=%.5f). Anomalies in window: %u/%u.",
                     trend_str, trend.mse_slope, trend.mse_variance,
                     static_cast<unsigned int>(trend.window_fill),
                     trend.roc_spike_detected ? "YES" : "no",
                     trend.roc_last,
                     static_cast<unsigned int>(trend.anomaly_count),
                     static_cast<unsigned int>(trend.window_fill));
            break;
        }

        case CMD_GET_FEATURE_ERRORS: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap, "No valid inference — feature error breakdown unavailable.");
            } else {
                snprintf(ans, cap,
                         "Feature errors (sq_err/contrib%%): "
                         "temp=%.5f/%.0f%% vib=%.5f/%.0f%% accel=%.5f/%.0f%% "
                         "volt=%.5f/%.0f%% curr=%.5f/%.0f%%. Primary: %s. Secondary: %s.",
                         ai.feature_sq_err[0], ai.feature_contribution_pct[0],
                         ai.feature_sq_err[1], ai.feature_contribution_pct[1],
                         ai.feature_sq_err[2], ai.feature_contribution_pct[2],
                         ai.feature_sq_err[3], ai.feature_contribution_pct[3],
                         ai.feature_sq_err[4], ai.feature_contribution_pct[4],
                         aiFeatureIndexToName(ai.primary_error_feature),
                         aiFeatureIndexToName(ai.secondary_error_feature));
            }
            break;
        }

        case CMD_GET_OUT_OF_RANGE: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap, "No valid inference — out-of-range info unavailable.");
            } else if (ai.out_of_range_mask == 0) {
                snprintf(ans, cap,
                         "All 5 features are within the training distribution (norm values in [0,1]).");
            } else {
                char oor_buf[160] = "";
                for (int i = 0; i < AI_FEATURE_COUNT; ++i) {
                    if ((ai.out_of_range_mask >> i) & 1) {
                        char entry[32];
                        snprintf(entry, sizeof(entry), "%s(%.3f) ",
                                 aiFeatureIndexToName(static_cast<uint8_t>(i)),
                                 ai.input_norm[i]);
                        strncat(oor_buf, entry, sizeof(oor_buf) - strlen(oor_buf) - 1);
                    }
                }
                snprintf(ans, cap,
                         "Features outside training range: %s— signals driven by real operating conditions beyond simulated training data.",
                         oor_buf);
            }
            break;
        }

        case CMD_EXPLAIN_LAST_ANOMALY: {
            if (st.operating_status == SYS_STATUS_SENSOR_FAULT ||
                st.operating_status == SYS_STATUS_AI_FAULT) {
                if (st.has_last_anomaly) {
                    char up_str[24];
                    blackboxFormatUptime(st.last_anomaly.uptime_ms, up_str, sizeof(up_str));
                    snprintf(ans, cap,
                             "Monitoring interrupted by %s. Prior anomaly at %s: "
                             "MSE=%.6f (%.2fx) grade=%s — primary=%s, secondary=%s. T=%.1fC Vib=%.3fg V=%.2fV.",
                             blackboxSystemStatusToString(st.operating_status), up_str,
                             st.last_anomaly.mse, st.last_anomaly.mse_ratio,
                             aiGradeToString(st.last_anomaly.grade),
                             aiFeatureIndexToName(st.last_anomaly.primary_error_feature),
                             aiFeatureIndexToName(st.last_anomaly.secondary_error_feature),
                             st.last_anomaly.temperature_c, st.last_anomaly.vibration_g,
                             st.last_anomaly.voltage_v);
                } else {
                    snprintf(ans, cap, "Monitoring interrupted by %s. No prior anomaly recorded.",
                             blackboxSystemStatusToString(st.operating_status));
                }
            } else if (ai.valid && ai.raw_anomaly) {
                const float p_pct = (ai.primary_error_feature < AI_FEATURE_COUNT)
                                        ? ai.feature_contribution_pct[ai.primary_error_feature] : 0.0f;
                const float s_pct = (ai.secondary_error_feature < AI_FEATURE_COUNT)
                                        ? ai.feature_contribution_pct[ai.secondary_error_feature] : 0.0f;
                snprintf(ans, cap,
                         "Active %s: MSE=%.6f (%.2fx) grade=%s score=%.1f/10. "
                         "Primary error: %s (%.0f%%), secondary: %s (%.0f%%). "
                         "T=%.1fC Vib=%.3fg Accel=%.3fg V=%.2fV I=%.2fA. %s",
                         (st.operating_status == SYS_STATUS_ANOMALY) ? "ANOMALY" : "PENDING ANOMALY",
                         ai.mse, ai.mse_ratio,
                         aiGradeToString(ai.grade), ai.severity_score,
                         aiFeatureIndexToName(ai.primary_error_feature), p_pct,
                         aiFeatureIndexToName(ai.secondary_error_feature), s_pct,
                         snap.temperature_c, snap.vibration_g, snap.accel_mag_g,
                         snap.voltage_v, snap.current_a,
                         aiGradeToAction(ai.grade));
            } else if (st.has_last_anomaly) {
                char up_str[24];
                blackboxFormatUptime(st.last_anomaly.uptime_ms, up_str, sizeof(up_str));
                snprintf(ans, cap,
                         "Currently NORMAL. Last anomaly at %s: MSE=%.6f (%.2fx) grade=%s — "
                         "primary=%s, secondary=%s. T=%.1fC V=%.2fV.",
                         up_str,
                         st.last_anomaly.mse, st.last_anomaly.mse_ratio,
                         aiGradeToString(st.last_anomaly.grade),
                         aiFeatureIndexToName(st.last_anomaly.primary_error_feature),
                         aiFeatureIndexToName(st.last_anomaly.secondary_error_feature),
                         st.last_anomaly.temperature_c, st.last_anomaly.voltage_v);
            } else {
                snprintf(ans, cap, "No anomaly detected since boot (status: %s).",
                         blackboxSystemStatusToString(st.operating_status));
            }
            break;
        }

        case CMD_GET_LAST_ANOMALY: {
            BlackBoxEvent evt;
            if (blackboxGetLastAnomaly(&evt)) {
                char up_str[24];
                blackboxFormatUptime(evt.uptime_ms, up_str, sizeof(up_str));
                snprintf(ans, cap,
                         "Last anomaly #%lu at %s: MSE=%.6f (%.2fx) grade=%s score=%.1f. "
                         "T=%.1fC Vib=%.3fg V=%.2fV I=%.2fA primary=%s.",
                         static_cast<unsigned long>(evt.seq_id), up_str,
                         evt.mse, evt.mse_ratio,
                         aiGradeToString(evt.grade), evt.severity_score,
                         evt.temperature_c, evt.vibration_g,
                         evt.voltage_v, evt.current_a,
                         aiFeatureIndexToName(evt.primary_error_feature));
            } else {
                snprintf(ans, cap, "No anomalies in RAM history since boot.");
            }
            break;
        }

        case CMD_GET_ANOMALY_COUNT: {
            snprintf(ans, cap,
                     "Anomalies: %lu confirmed episodes, %lu anomalous frames out of %lu valid inferences. "
                     "Trend alerts: %lu.",
                     static_cast<unsigned long>(st.total_anomaly_count),
                     static_cast<unsigned long>(st.total_anomaly_frames),
                     static_cast<unsigned long>(st.total_inference_count),
                     static_cast<unsigned long>(st.trend_alert_count));
            break;
        }

        case CMD_GET_RECENT_EVENTS: {
            BlackBoxEvent evt;
            if (blackboxGetRecentEvent(0, &evt)) {
                char up_str[24];
                blackboxFormatUptime(evt.uptime_ms, up_str, sizeof(up_str));
                snprintf(ans, cap,
                         "Events: %u/%u in RAM (overwritten=%lu). Latest #%lu: %s (%s) at %s — grade=%s AI=%s.",
                         static_cast<unsigned int>(blackboxGetEventCount()),
                         static_cast<unsigned int>(blackboxGetEventCapacity()),
                         static_cast<unsigned long>(st.overflow_overwrite_count),
                         static_cast<unsigned long>(evt.seq_id),
                         blackboxEventTypeToString(evt.type),
                         blackboxSeverityToString(evt.severity),
                         up_str,
                         aiGradeToString(evt.grade),
                         aiClassificationToString(evt.ai_class));
            } else {
                snprintf(ans, cap, "No events recorded yet.");
            }
            break;
        }

        case CMD_GET_SENSOR_HEALTH: {
            const uint8_t valid_count = countValidFeatures(snap);
            const bool all_ok         = validateSensorData(snap);
            snprintf(ans, cap,
                     "Sensors (%u/5 valid, %s%s): T=%s Vib=%s Accel=%s V=%s I=%s. Faults: %lu.",
                     static_cast<unsigned int>(valid_count),
                     all_ok ? "FULL" : validateSensorDataMinimum(snap) ? "DEGRADED" : "FAULT",
                     mode_tag,
                     sensorErrorToString(snap.temp_err),
                     sensorErrorToString(snap.vib_err),
                     sensorErrorToString(snap.accel_err),
                     sensorErrorToString(snap.volt_err),
                     sensorErrorToString(snap.curr_err),
                     static_cast<unsigned long>(st.total_sensor_fault_count));
            break;
        }

        case CMD_GET_UPTIME: {
            char up_str[24];
            blackboxFormatUptime(blackboxGetUptimeMs(), up_str, sizeof(up_str));
            snprintf(ans, cap, "Uptime: %s. Inferences: %lu. Boot #%lu.",
                     up_str,
                     static_cast<unsigned long>(st.total_inference_count),
                     static_cast<unsigned long>(st.boot_count_nvs));
            break;
        }

        case CMD_GET_BOOT_COUNT: {
            snprintf(ans, cap,
                     "Boot count (NVS): %lu. Inferences this session: %lu. NVS: %s.",
                     static_cast<unsigned long>(st.boot_count_nvs),
                     static_cast<unsigned long>(st.total_inference_count),
                     st.persistent_storage_enabled ? "OK" : "unavailable");
            break;
        }

        case CMD_GET_BLE_STATUS: {
            if (ble_connected) {
                snprintf(ans, cap, "BLE: %s CONNECTED.", BLE_DEVICE_NAME);
            } else if (ble_advertising) {
                snprintf(ans, cap, "BLE: %s DISCONNECTED (advertising).", BLE_DEVICE_NAME);
            } else {
                snprintf(ans, cap, "BLE: %s DISCONNECTED (not advertising).", BLE_DEVICE_NAME);
            }
            break;
        }

        case CMD_GET_MODEL_STATUS: {
            if (model.initialized) {
                snprintf(ans, cap,
                         "Model: %u B, %s→%s, arena %u/%u B, threshold=%.6f (%s), features=%d, inferences=%lu.",
                         static_cast<unsigned int>(model.model_size_bytes),
                         aiTensorTypeToString(model.input_type),
                         aiTensorTypeToString(model.output_type),
                         static_cast<unsigned int>(model.arena_used_bytes),
                         static_cast<unsigned int>(model.arena_total_bytes),
                         model.threshold,
                         model.threshold_from_nvs ? "NVS" : "default",
                         AI_FEATURE_COUNT,
                         static_cast<unsigned long>(model.total_inferences));
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "Model FAILED to initialize: %s.",
                         aiInitErrorToString(model.init_error));
            }
            break;
        }

        case CMD_RUN_DIAGNOSTICS: {
            char up_str[24];
            blackboxFormatUptime(blackboxGetUptimeMs(), up_str, sizeof(up_str));
            const char* ble_tag = ble_connected ? "CONN" : (ble_advertising ? "ADV" : "OFF");
            snprintf(ans, cap,
                     "Diag: %s | Sensors=%u/5 | Model=%s | Arena=%u/%u B | "
                     "MSE=%.6f Grade=%s Score=%.1f | Inf=%lu us | "
                     "Anom=%lu Faults=%lu Boot=%lu BLE=%s Up=%s NVS=%s.",
                     blackboxSystemStatusToString(st.operating_status),
                     static_cast<unsigned int>(countValidFeatures(snap)),
                     model.initialized ? "OK" : aiInitErrorToString(model.init_error),
                     static_cast<unsigned int>(model.arena_used_bytes),
                     static_cast<unsigned int>(model.arena_total_bytes),
                     ai.valid ? ai.mse : NAN,
                     aiGradeToString(ai.grade),
                     ai.severity_score,
                     static_cast<unsigned long>(ai.inference_time_us),
                     static_cast<unsigned long>(st.total_anomaly_count),
                     static_cast<unsigned long>(st.total_sensor_fault_count),
                     static_cast<unsigned long>(st.boot_count_nvs),
                     ble_tag, up_str,
                     st.persistent_storage_enabled ? "OK" : "N/A");
            break;
        }

        case CMD_START_CALIBRATION: {
            if (st.calibration_active) {
                snprintf(ans, cap,
                         "Calibration already in progress (%u/%d samples collected).",
                         static_cast<unsigned int>(st.calibration_sample_count),
                         CALIBRATION_MIN_SAMPLES);
            } else if (!model.initialized) {
                out_response->valid = false;
                snprintf(ans, cap, "Cannot calibrate — AI model not initialized.");
            } else {
                blackboxStartCalibration();
                snprintf(ans, cap,
                         "Calibration started. Collecting %d samples at 2 Hz (~%d seconds). "
                         "Keep system in NORMAL operating condition during calibration.",
                         CALIBRATION_MIN_SAMPLES, CALIBRATION_MIN_SAMPLES / 2);
            }
            break;
        }

        case CMD_ABORT_CALIBRATION: {
            if (!st.calibration_active) {
                snprintf(ans, cap, "No calibration in progress.");
            } else {
                blackboxAbortCalibration();
                snprintf(ans, cap, "Calibration aborted. Threshold unchanged (%.6f).",
                         st.frozen_threshold);
            }
            break;
        }

        case CMD_GET_CALIBRATION_STATUS: {
            if (st.calibration_active) {
                const int pct = static_cast<int>(
                    (static_cast<float>(st.calibration_sample_count) /
                     static_cast<float>(CALIBRATION_MIN_SAMPLES)) * 100.0f
                );
                snprintf(ans, cap,
                         "Calibration ACTIVE: %u/%d samples (%d%%). "
                         "Max MSE seen so far: %.6f.",
                         static_cast<unsigned int>(st.calibration_sample_count),
                         CALIBRATION_MIN_SAMPLES, pct,
                         st.calibration_mse_max);
            } else if (st.threshold_from_nvs) {
                snprintf(ans, cap,
                         "Calibration complete. Threshold %.6f loaded from NVS (boot #%lu).",
                         st.frozen_threshold,
                         static_cast<unsigned long>(st.boot_count_nvs));
            } else {
                snprintf(ans, cap,
                         "No calibration done yet. Using default threshold %.6f. "
                         "Say 'start calibration' to calibrate on real hardware.",
                         st.frozen_threshold);
            }
            break;
        }

        // ================================================================
        // CAR DOMAIN COMMANDS
        // ================================================================

        case CMD_CAR_IS_IT_SAFE_TO_DRIVE: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap,
                         "SAFETY UNKNOWN — AI monitoring is offline (sensors: %u/5 valid). "
                         "Do NOT drive until all sensors are confirmed operational.",
                         static_cast<unsigned int>(countValidFeatures(snap)));
                break;
            }
            switch (ai.grade) {
                case GRADE_NORMAL:
                    snprintf(ans, cap,
                             "YES — safe to drive. All car systems read normal: "
                             "engine %.1fC, vibration %.3fg, battery %.2fV, current %.2fA. "
                             "AI grade: NORMAL (confidence %.0f%%). Continue driving normally.",
                             snap.temperature_c, snap.vibration_g,
                             snap.voltage_v, snap.current_a,
                             ai.confidence * 100.0f);
                    break;
                case GRADE_LOW:
                    snprintf(ans, cap,
                             "CAUTION — drive with care. A minor anomaly is detected (grade LOW, score %.1f/10). "
                             "Engine %.1fC, battery %.2fV, vibration %.3fg. "
                             "Primary concern: %s. Monitor closely; plan a workshop visit soon.",
                             ai.severity_score, snap.temperature_c,
                             snap.voltage_v, snap.vibration_g,
                             aiFeatureIndexToName(ai.primary_error_feature));
                    break;
                case GRADE_MEDIUM:
                    snprintf(ans, cap,
                             "DRIVE TO WORKSHOP — do not ignore. Grade MEDIUM (score %.1f/10). "
                             "Engine %.1fC, battery %.2fV, primary fault: %s. "
                             "Avoid high speeds or long trips until repaired.",
                             ai.severity_score, snap.temperature_c,
                             snap.voltage_v,
                             aiFeatureIndexToName(ai.primary_error_feature));
                    break;
                case GRADE_HIGH: {
                    const float p_pct = (ai.primary_error_feature < AI_FEATURE_COUNT)
                                            ? ai.feature_contribution_pct[ai.primary_error_feature] : 0.0f;
                    snprintf(ans, cap,
                             "DO NOT DRIVE FAR — grade HIGH (score %.1f/10). "
                             "Engine %.1fC, vibration %.3fg, battery %.2fV. "
                             "Primary fault: %s (%.0f%% of error). Pull over when safe and inspect immediately.",
                             ai.severity_score, snap.temperature_c,
                             snap.vibration_g, snap.voltage_v,
                             aiFeatureIndexToName(ai.primary_error_feature),
                             p_pct);
                    break;
                }
                case GRADE_CRITICAL:
                default:
                    snprintf(ans, cap,
                             "STOP IMMEDIATELY — grade CRITICAL (score %.1f/10). "
                             "Engine %.1fC, battery %.2fV, vibration %.3fg. "
                             "Primary: %s, secondary: %s. Risk of serious damage or accident. "
                             "Pull over safely and call for assistance.",
                             ai.severity_score, snap.temperature_c,
                             snap.voltage_v, snap.vibration_g,
                             aiFeatureIndexToName(ai.primary_error_feature),
                             aiFeatureIndexToName(ai.secondary_error_feature));
                    break;
            }
            break;
        }

        case CMD_CAR_WHAT_IS_WRONG: {
            if (!ai.valid || !ai.raw_anomaly) {
                if (st.has_last_anomaly) {
                    char up_str[24];
                    blackboxFormatUptime(st.last_anomaly.uptime_ms, up_str, sizeof(up_str));
                    snprintf(ans, cap,
                             "Currently no active fault. Last recorded fault at %s: "
                             "primary fault was %s (secondary: %s). "
                             "Engine was %.1fC, battery %.2fV.",
                             up_str,
                             aiFeatureIndexToName(st.last_anomaly.primary_error_feature),
                             aiFeatureIndexToName(st.last_anomaly.secondary_error_feature),
                             st.last_anomaly.temperature_c, st.last_anomaly.voltage_v);
                } else {
                    snprintf(ans, cap,
                             "No fault detected. All car systems normal. "
                             "Engine %.1fC, battery %.2fV, vibration %.3fg, current %.2fA.",
                             snap.temperature_c, snap.voltage_v,
                             snap.vibration_g, snap.current_a);
                }
            } else {
                // Active anomaly — translate sensor errors into car-language
                const uint8_t pf  = ai.primary_error_feature;
                const uint8_t sf  = ai.secondary_error_feature;
                const float   pct = (pf < AI_FEATURE_COUNT) ? ai.feature_contribution_pct[pf] : 0.0f;

                // Build car-domain fault description from primary feature
                const char* fault_desc = "";
                const char* car_part   = "";
                if (pf == 0) {
                    fault_desc = snap.temperature_c > 100.0f
                        ? "ENGINE OVERHEATING — coolant/engine temperature too high"
                        : "Abnormal engine temperature";
                    car_part = "Check coolant level, radiator, thermostat, water pump.";
                } else if (pf == 1) {
                    fault_desc = snap.vibration_g > 0.6f
                        ? "SEVERE ENGINE OR WHEEL VIBRATION"
                        : "Abnormal vibration detected";
                    car_part = "Check wheel balance, tyre pressure, engine mounts, driveshaft.";
                } else if (pf == 2) {
                    fault_desc = "Abnormal shock/suspension response";
                    car_part = "Check shock absorbers, suspension, tyre pressure.";
                } else if (pf == 3) {
                    fault_desc = snap.voltage_v < 12.0f
                        ? "LOW BATTERY VOLTAGE — battery may be dying or alternator failing"
                        : snap.voltage_v > 15.0f
                        ? "OVERVOLTAGE — alternator may be overcharging"
                        : "Abnormal battery/charging voltage";
                    car_part = "Check car battery, alternator, charging circuit.";
                } else if (pf == 4) {
                    fault_desc = snap.current_a > 20.0f
                        ? "HIGH ELECTRICAL LOAD — possible short circuit or relay fault"
                        : "Abnormal electrical current draw";
                    car_part = "Check fuses, relays, alternator output, electrical accessories.";
                }

                snprintf(ans, cap,
                         "FAULT DETECTED — Class: %s (%.0f%%), Grade %s (%.1f/10). "
                         "Primary: %s (%.0f%%). %s "
                         "Engine=%.1fC Vib=%.3fg Batt=%.2fV Curr=%.2fA. %s",
                         aiFaultClassToString(ai.predicted_fault),
                         ai.predicted_fault_conf * 100.0f,
                         aiGradeToString(ai.grade), ai.severity_score,
                         fault_desc, pct, car_part,
                         snap.temperature_c, snap.vibration_g,
                         snap.voltage_v, snap.current_a,
                         aiGradeToAction(ai.grade));
                (void)sf;
            }
            break;
        }

        case CMD_CAR_HOW_TO_FIX: {
            if (!ai.valid || !ai.raw_anomaly) {
                snprintf(ans, cap,
                         "No active fault detected — nothing to fix right now. "
                         "Car is reading normal (engine %.1fC, batt %.2fV, vib %.3fg). "
                         "Perform routine maintenance: check oil, coolant, tyre pressure, and battery terminals regularly.",
                         snap.temperature_c, snap.voltage_v, snap.vibration_g);
                break;
            }
            const uint8_t pf = ai.primary_error_feature;
            // Per-feature repair guidance
            const char* steps = "";
            if (pf == 0) {
                if (snap.temperature_c > 110.0f) {
                    steps = "1) STOP ENGINE immediately — risk of head gasket failure. "
                            "2) Let engine cool for 30 min before opening bonnet. "
                            "3) Check coolant level in expansion tank (cold engine only). "
                            "4) Check for coolant leaks under the car. "
                            "5) Check radiator fan operation. "
                            "6) If coolant OK, suspect thermostat or water pump — take to mechanic.";
                } else if (snap.temperature_c > 95.0f) {
                    steps = "1) Reduce engine load (turn off A/C, slow down). "
                            "2) Check coolant level when engine is COLD. "
                            "3) Inspect radiator for blockages or leaks. "
                            "4) Check coolant fan fuse and relay. "
                            "5) Schedule workshop visit — possible thermostat fault.";
                } else {
                    steps = "1) Monitor engine temperature gauge on dashboard. "
                            "2) Check coolant level and top up if low. "
                            "3) Ensure no leaks visible under the car. "
                            "4) Replace coolant if older than 2 years.";
                }
            } else if (pf == 1) {
                if (snap.vibration_g > 0.6f) {
                    steps = "1) Pull over safely and check all 4 tyres for damage or pressure loss. "
                            "2) Inspect for loose wheel nuts. "
                            "3) Check for bent rim or unbalanced wheel. "
                            "4) At workshop: balance wheels and check driveshaft for damage. "
                            "5) Check engine mounts if vibration felt through steering.";
                } else {
                    steps = "1) Check tyre pressures (inflate to manufacturer spec). "
                            "2) Schedule wheel alignment and balance check. "
                            "3) Inspect engine mounts for wear. "
                            "4) Check exhaust system for loose brackets.";
                }
            } else if (pf == 2) {
                steps = "1) Check tyre pressures on all 4 wheels. "
                        "2) Inspect shock absorbers for oil leaks. "
                        "3) Drive slowly over bumps — listen for knocking sounds. "
                        "4) At workshop: inspect suspension bushings, ball joints, and shock absorbers. "
                        "5) Consider replacing worn suspension components.";
            } else if (pf == 3) {
                if (snap.voltage_v < 11.5f) {
                    steps = "1) URGENT — do not turn engine off, you may not restart. "
                            "2) Drive directly to nearest garage or auto parts store. "
                            "3) Have battery load-tested (battery may need replacement). "
                            "4) Have alternator output checked (should be 13.8–14.4V when running). "
                            "5) Check battery terminals for corrosion — clean with baking soda solution.";
                } else if (snap.voltage_v > 15.0f) {
                    steps = "1) Possible alternator overcharging — can damage battery. "
                            "2) Take to electrician immediately. "
                            "3) Have voltage regulator inside alternator tested. "
                            "4) Do not leave vehicle on charge overnight.";
                } else {
                    steps = "1) Check battery terminal tightness and corrosion. "
                            "2) Have battery tested (should hold 12.6V fully charged). "
                            "3) Have alternator tested at idle and rev (should read 13.8–14.4V). "
                            "4) Check for parasitic drain if battery goes flat overnight.";
                }
            } else if (pf == 4) {
                if (snap.current_a > 20.0f) {
                    steps = "1) POSSIBLE SHORT CIRCUIT — switch off non-essential electrical loads. "
                            "2) Check all fuses in fuse box (under bonnet and dashboard). "
                            "3) Do NOT ignore — high current can cause fire. "
                            "4) Take to auto electrician for circuit diagnosis.";
                } else {
                    steps = "1) Check if any electrical accessories were left on. "
                            "2) Inspect alternator belt for wear or slipping. "
                            "3) Have alternator output tested. "
                            "4) Check fuse box for blown or discoloured fuses.";
                }
            } else {
                steps = "1) Run full diagnostics (say 'run diagnostics'). "
                        "2) Review the fault history (say 'show fault history'). "
                        "3) Check all fluid levels: oil, coolant, brake fluid. "
                        "4) Take to a qualified mechanic for a code scan.";
            }

            snprintf(ans, cap,
                     "HOW TO FIX — Primary fault: %s (grade %s, score %.1f/10). "
                     "%s",
                     aiFeatureIndexToName(pf),
                     aiGradeToString(ai.grade), ai.severity_score,
                     steps);
            break;
        }

        case CMD_CAR_ENGINE_TEMP: {
            const bool t_ok = (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) != 0;
            if (!t_ok) {
                out_response->valid = false;
                snprintf(ans, cap,
                         "Engine temperature sensor unavailable (%s). "
                         "If dashboard temp gauge is rising, pull over immediately.",
                         sensorErrorToString(snap.temp_err));
                break;
            }
            const float t = snap.temperature_c;
            if (t > 110.0f) {
                snprintf(ans, cap,
                         "CRITICAL OVERHEAT — %.1fC. Stop engine NOW. "
                         "Risk of head gasket failure, engine seizure. "
                         "Do NOT open coolant cap until cold (burns risk). Call for tow.",
                         t);
            } else if (t > 100.0f) {
                snprintf(ans, cap,
                         "HIGH ENGINE TEMP — %.1fC (normal 80-95C). "
                         "Reduce load, turn off A/C, monitor closely. "
                         "Check coolant level when cold. Drive to workshop today. "
                         "Rate of change: %+.2fC/s.",
                         t, snap.temp_rate_c_s);
            } else if (t > 95.0f) {
                snprintf(ans, cap,
                         "Elevated engine temp — %.1fC (normal 80-95C). "
                         "Could be heavy traffic, hot day, or early cooling issue. "
                         "Monitor. Rate: %+.2fC/s.",
                         t, snap.temp_rate_c_s);
            } else if (t < 40.0f) {
                snprintf(ans, cap,
                         "Cold engine — %.1fC. Normal at startup. "
                         "Avoid high revs until needle reaches normal (80-95C). "
                         "Rate: %+.2fC/s.",
                         t, snap.temp_rate_c_s);
            } else {
                snprintf(ans, cap,
                         "Engine temp NORMAL — %.1fC (expected 80-95C when warm). "
                         "No thermal fault detected. Rate: %+.2fC/s.",
                         t, snap.temp_rate_c_s);
            }
            break;
        }

        case CMD_CAR_BATTERY: {
            const bool v_ok = (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) != 0;
            const bool i_ok = (snap.valid_flags & SENSOR_FLAG_CURR_VALID) != 0;
            if (!v_ok) {
                out_response->valid = false;
                snprintf(ans, cap,
                         "Battery sensor unavailable (%s). "
                         "If dashboard battery light is on, do not turn engine off.",
                         sensorErrorToString(snap.volt_err));
                break;
            }
            const float v = snap.voltage_v;

            if (v < 11.0f) {
                snprintf(ans, cap,
                         "CRITICAL — Battery voltage %.2fV (normal: 12.6V static, 13.8-14.4V running). "
                         "Battery near dead. Do NOT switch off engine — may not restart. "
                         "Drive to garage immediately. Have battery and alternator tested.",
                         v);
            } else if (v < 12.0f) {
                snprintf(ans, cap,
                         "LOW battery — %.2fV (normal 12.6V). "
                         "%s"
                         "Battery may be failing or alternator undercharging. "
                         "Have load test done. Check alternator belt.",
                         v,
                         i_ok ? "" : "");
            } else if (v > 15.0f) {
                snprintf(ans, cap,
                         "OVERVOLTAGE — %.2fV (max safe 14.4V when running). "
                         "Alternator may be overcharging — can damage battery. "
                         "Take to auto electrician. Check voltage regulator.",
                         v);
            } else if (v >= 13.8f && v <= 14.4f) {
                snprintf(ans, cap,
                         "Battery GOOD — %.2fV (alternator charging correctly, 13.8-14.4V). "
                         "%s"
                         "No charging fault detected.",
                         v,
                         i_ok ? "" : "");
            } else {
                snprintf(ans, cap,
                         "Battery voltage %.2fV — normal range. "
                         "%sRate: %+.3fV/s.",
                         v,
                         i_ok ? "" : "",
                         snap.volt_rate_v_s);
            }
            break;
        }

        case CMD_CAR_VIBRATION: {
            const bool vib_ok = (snap.valid_flags & SENSOR_FLAG_VIB_VALID) != 0;
            if (!vib_ok) {
                out_response->valid = false;
                snprintf(ans, cap,
                         "Vibration sensor unavailable (%s). "
                         "If car is physically shaking, reduce speed and inspect tyres.",
                         sensorErrorToString(snap.vib_err));
                break;
            }
            const float vib = snap.vibration_g;
            if (vib > 0.6f) {
                snprintf(ans, cap,
                         "SEVERE VIBRATION — %.3fg RMS. Possible: tyre blowout, wheel damage, engine misfire, driveshaft. "
                         "Reduce speed carefully. Pull over. Inspect tyres and wheels. Do NOT drive at speed.",
                         vib);
            } else if (vib > 0.3f) {
                snprintf(ans, cap,
                         "HIGH VIBRATION — %.3fg RMS. Causes: unbalanced wheels, worn tyres, engine mounts, brake disc warp. "
                         "Check tyre pressures now. Book wheel balance and alignment. "
                         "Inspect brake discs if vibration worsens under braking.",
                         vib);
            } else if (vib > 0.15f) {
                snprintf(ans, cap,
                         "MODERATE VIBRATION — %.3fg RMS. "
                         "Possible: slight wheel imbalance, minor tyre wear, minor engine roughness. "
                         "Monitor. Book tyre balance and rotation at next service.",
                         vib);
            } else {
                snprintf(ans, cap,
                         "Vibration NORMAL — %.3fg RMS. No significant engine or wheel vibration detected.",
                         vib);
            }
            break;
        }

        case CMD_CAR_ELECTRICAL: {
            const bool v_ok = (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) != 0;
            const bool i_ok = (snap.valid_flags & SENSOR_FLAG_CURR_VALID) != 0;
            if (!v_ok && !i_ok) {
                out_response->valid = false;
                snprintf(ans, cap,
                         "Electrical sensors unavailable. Cannot assess charging system.");
                break;
            }
            const float v = v_ok ? snap.voltage_v : NAN;
            const float i = i_ok ? snap.current_a  : NAN;
            const float p = (v_ok && i_ok) ? snap.power_w : NAN;

            const bool low_volt     = v_ok && v < 12.0f;
            const bool over_volt    = v_ok && v > 15.0f;
            const bool high_current = i_ok && i > 20.0f;
            const bool is_anomaly   = ai.valid && ai.raw_anomaly &&
                                      (ai.primary_error_feature == 3 ||
                                       ai.primary_error_feature == 4);

            if (high_current) {
                snprintf(ans, cap,
                         "HIGH CURRENT DRAW — %.2fA (normal < 10A at idle). "
                         "Battery %.2fV. Possible short circuit or relay stuck on. "
                         "Check fuse box immediately. Do not leave unattended. "
                         "Take to auto electrician for circuit tracing.",
                         i, v_ok ? v : NAN);
            } else if (over_volt) {
                snprintf(ans, cap,
                         "OVERVOLTAGE — %.2fV (normal 13.8-14.4V). Current: %.2fA. "
                         "Alternator voltage regulator may have failed. "
                         "Overcharging damages battery rapidly. See auto electrician today.",
                         v, i_ok ? i : NAN);
            } else if (low_volt) {
                snprintf(ans, cap,
                         "CHARGING FAULT — Battery %.2fV when running (normal 13.8-14.4V). "
                         "Current: %.2f A. Alternator may not be charging. "
                         "Check alternator belt, fuse, and wiring. Have alternator tested urgently.",
                         v, i_ok ? i : 0.0f);
            } else if (is_anomaly) {
                snprintf(ans, cap,
                         "ELECTRICAL ANOMALY — Grade %s. Batt %.2fV, Current %.2fA, Power %.1fW. "
                         "Primary: %s. %s",
                         aiGradeToString(ai.grade),
                         v_ok ? v : NAN, i_ok ? i : NAN, !isnan(p) ? p : NAN,
                         aiFeatureIndexToName(ai.primary_error_feature),
                         aiGradeToAction(ai.grade));
            } else {
                snprintf(ans, cap,
                         "Electrical system NORMAL — Batt %.2fV, Current %.2fA, Power %.1fW. "
                         "Charging voltage in range (13.8-14.4V = healthy alternator).",
                         v_ok ? v : NAN, i_ok ? i : NAN, !isnan(p) ? p : NAN);
            }
            break;
        }

        case CMD_CAR_FAULT_HISTORY: {
            const uint8_t count = blackboxGetEventCount();
            if (count == 0) {
                snprintf(ans, cap,
                         "No fault history recorded this session (boot #%lu). "
                         "Car has been running normally since last power-on.",
                         static_cast<unsigned long>(st.boot_count_nvs));
                break;
            }
            // Show last 3 fault events
            char history[380] = "";
            uint8_t shown = 0;
            for (uint8_t i = 0; i < count && shown < 3; ++i) {
                BlackBoxEvent evt;
                if (!blackboxGetRecentEvent(i, &evt)) continue;
                if (evt.type != EVENT_AI_ANOMALY  &&
                    evt.type != EVENT_SENSOR_FAULT &&
                    evt.type != EVENT_AI_FAULT     &&
                    evt.type != EVENT_TREND_RISING) continue;
                char up_str[24];
                blackboxFormatUptime(evt.uptime_ms, up_str, sizeof(up_str));

                // Translate to car terms
                const char* car_fault = "";
                if (evt.type == EVENT_AI_ANOMALY) {
                    if      (evt.primary_error_feature == 0) car_fault = "Engine temp fault";
                    else if (evt.primary_error_feature == 1) car_fault = "Engine/wheel vibration";
                    else if (evt.primary_error_feature == 2) car_fault = "Suspension/shock fault";
                    else if (evt.primary_error_feature == 3) car_fault = "Battery/charging fault";
                    else if (evt.primary_error_feature == 4) car_fault = "Electrical current fault";
                    else                                     car_fault = "AI anomaly";
                } else if (evt.type == EVENT_SENSOR_FAULT) {
                    car_fault = "Sensor disconnected";
                } else if (evt.type == EVENT_AI_FAULT) {
                    car_fault = "AI monitor offline";
                } else if (evt.type == EVENT_TREND_RISING) {
                    car_fault = "Worsening fault trend";
                }

                char entry[120];
                snprintf(entry, sizeof(entry),
                         "[%s] %s grade=%s score=%.1f; ",
                         up_str, car_fault,
                         aiGradeToString(evt.grade), evt.severity_score);
                strncat(history, entry, sizeof(history) - strlen(history) - 1);
                shown++;
            }

            if (shown == 0) {
                snprintf(ans, cap,
                         "No fault events in history (boot #%lu). Car running normally.",
                         static_cast<unsigned long>(st.boot_count_nvs));
            } else {
                snprintf(ans, cap,
                         "Fault history (last %u, boot #%lu, total anomalies=%lu): %s",
                         shown,
                         static_cast<unsigned long>(st.boot_count_nvs),
                         static_cast<unsigned long>(st.total_anomaly_count),
                         history);
            }
            break;
        }

        case CMD_CAR_URGENCY: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap,
                         "Urgency UNKNOWN — AI offline (sensors: %u/5). "
                         "If car feels wrong, stop driving and call for help.",
                         static_cast<unsigned int>(countValidFeatures(snap)));
                break;
            }
            switch (ai.grade) {
                case GRADE_NORMAL:
                    snprintf(ans, cap,
                             "URGENCY: LOW — no fault detected. Continue driving normally. "
                             "Engine %.1fC, battery %.2fV, vibration %.3fg all normal.",
                             snap.temperature_c, snap.voltage_v, snap.vibration_g);
                    break;
                case GRADE_LOW:
                    snprintf(ans, cap,
                             "URGENCY: LOW-MEDIUM — minor anomaly (score %.1f/10). "
                             "You can keep driving today but book a garage appointment within 1-2 days. "
                             "Primary concern: %s. Watch for worsening.",
                             ai.severity_score,
                             aiFeatureIndexToName(ai.primary_error_feature));
                    break;
                case GRADE_MEDIUM:
                    snprintf(ans, cap,
                             "URGENCY: MEDIUM — fault confirmed (score %.1f/10). "
                             "Drive to nearest garage today. Avoid motorway driving. "
                             "Primary: %s. Do not delay — could worsen quickly.",
                             ai.severity_score,
                             aiFeatureIndexToName(ai.primary_error_feature));
                    break;
                case GRADE_HIGH:
                    snprintf(ans, cap,
                             "URGENCY: HIGH — significant fault (score %.1f/10). "
                             "STOP at next safe place. Do NOT continue a long journey. "
                             "Call breakdown service or drive very slowly to nearest garage. "
                             "Primary fault: %s. Secondary: %s.",
                             ai.severity_score,
                             aiFeatureIndexToName(ai.primary_error_feature),
                             aiFeatureIndexToName(ai.secondary_error_feature));
                    break;
                case GRADE_CRITICAL:
                default:
                    snprintf(ans, cap,
                             "URGENCY: CRITICAL — PULL OVER NOW (score %.1f/10). "
                             "Engine %.1fC, battery %.2fV, vibration %.3fg. "
                             "Continuing to drive risks accident or severe mechanical damage. "
                             "Switch on hazard lights, coast to a safe stop, call for roadside assistance.",
                             ai.severity_score,
                             snap.temperature_c, snap.voltage_v, snap.vibration_g);
                    break;
            }
            break;
        }

        case CMD_CAR_FULL_REPORT: {
            const bool t_ok   = (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) != 0;
            const bool vib_ok = (snap.valid_flags & SENSOR_FLAG_VIB_VALID)  != 0;
            const bool v_ok   = (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) != 0;
            const bool i_ok   = (snap.valid_flags & SENSOR_FLAG_CURR_VALID) != 0;
            char up_str[24];
            blackboxFormatUptime(blackboxGetUptimeMs(), up_str, sizeof(up_str));

            snprintf(ans, cap,
                     "CAR REPORT [%s, boot #%lu]: "
                     "STATUS=%s | Grade=%s | Score=%.1f/10 | "
                     "Engine=%s | "
                     "Battery=%s | "
                     "Vibration=%s | "
                     "Current=%s | "
                     "Faults=%lu | Trend=%s. %s",
                     up_str,
                     static_cast<unsigned long>(st.boot_count_nvs),
                     blackboxSystemStatusToString(st.operating_status),
                     aiGradeToString(ai.grade), ai.valid ? ai.severity_score : 0.0f,
                     t_ok   ? (snap.temperature_c > 100.0f ? "OVERHEAT"
                                : snap.temperature_c > 95.0f ? "HIGH"
                                : "OK") : "SENSOR_ERR",
                     v_ok   ? (snap.voltage_v < 12.0f ? "LOW"
                                : snap.voltage_v > 15.0f ? "OVER"
                                : "OK") : "SENSOR_ERR",
                     vib_ok ? (snap.vibration_g > 0.4f ? "HIGH"
                                : snap.vibration_g > 0.15f ? "MODERATE"
                                : "OK") : "SENSOR_ERR",
                     i_ok   ? (snap.current_a > 20.0f ? "HIGH"
                                : "OK") : "SENSOR_ERR",
                     static_cast<unsigned long>(st.total_anomaly_count),
                     aiTrendToString(trend.direction),
                     ai.valid && ai.raw_anomaly
                         ? aiGradeToAction(ai.grade)
                         : "All car systems reading within normal parameters.");
            break;
        }

        case CMD_GET_WATCHDOG_STATUS: {
            const AiWatchdogStatus& wdg = aiWatchdogGetStatus();
            snprintf(ans, cap,
                     "AI Watchdog: %s | Healthy=%s | Fault=%s | "
                     "LastValidMs=%lu | ConsecErrors=%u | FrozenCount=%u | "
                     "TotalFaults=%lu | ReInitCount=%lu | LastMSE=%.6f.",
                     wdg.healthy ? "HEALTHY" : "FAULT",
                     wdg.healthy ? "YES" : "NO",
                     aiWatchdogFaultToString(wdg.fault),
                     static_cast<unsigned long>(wdg.last_valid_ms),
                     static_cast<unsigned int>(wdg.consecutive_errors),
                     static_cast<unsigned int>(wdg.frozen_mse_count),
                     static_cast<unsigned long>(wdg.total_fault_count),
                     static_cast<unsigned long>(wdg.total_reinit_count),
                     wdg.last_mse);
            break;
        }

        case CMD_GET_FUSION_STATE: {
            // Build fusion from latest snapshot
            const bool t_ok   = (snap.valid_flags & SENSOR_FLAG_TEMP_VALID)  != 0;
            const bool vib_ok = (snap.valid_flags & SENSOR_FLAG_VIB_VALID)   != 0;
            const bool acc_ok = (snap.valid_flags & SENSOR_FLAG_ACCEL_VALID) != 0;
            const bool v_ok   = (snap.valid_flags & SENSOR_FLAG_VOLT_VALID)  != 0;
            const bool i_ok   = (snap.valid_flags & SENSOR_FLAG_CURR_VALID)  != 0;

            // Inline fusion computation (avoid including ai_fusion.h in .cpp — use raw logic)
            bool thermal_vib  = t_ok && vib_ok && snap.temperature_c > 95.0f && snap.vibration_g > 0.35f;
            bool batt_load    = v_ok && i_ok   && snap.voltage_v < 12.0f && snap.current_a > 18.0f;
            bool thermal_elec = t_ok && i_ok   && snap.temperature_c > 95.0f && snap.current_a > 18.0f;
            bool susp_shock   = acc_ok && vib_ok && snap.accel_mag_g > 1.25f && snap.vibration_g > 0.35f;
            bool pwr_anom     = v_ok && i_ok   && (snap.voltage_v * snap.current_a) > 280.0f;
            bool any_fusion   = thermal_vib || batt_load || thermal_elec || susp_shock || pwr_anom;

            if (!any_fusion) {
                snprintf(ans, cap,
                         "Sensor Fusion: NO compound faults detected. "
                         "Engine %.1fC, batt %.2fV, vib %.3fg, current %.2fA — "
                         "all operating independently and within normal coupling patterns.",
                         snap.temperature_c, snap.voltage_v, snap.vibration_g, snap.current_a);
            } else {
                char flags[200] = "";
                if (thermal_vib)  strncat(flags, "THERMAL+VIBRATION | ",  sizeof(flags)-strlen(flags)-1);
                if (batt_load)    strncat(flags, "BATTERY+HIGH_LOAD | ",  sizeof(flags)-strlen(flags)-1);
                if (thermal_elec) strncat(flags, "THERMAL+ELECTRICAL | ", sizeof(flags)-strlen(flags)-1);
                if (susp_shock)   strncat(flags, "SUSPENSION_SHOCK | ",   sizeof(flags)-strlen(flags)-1);
                if (pwr_anom)     strncat(flags, "POWER_ANOMALY | ",      sizeof(flags)-strlen(flags)-1);
                snprintf(ans, cap,
                         "FUSION ALERT: %s"
                         "Engine=%.1fC Vib=%.3fg Batt=%.2fV Curr=%.2fA. "
                         "Compound faults are more serious than single-sensor anomalies — inspect immediately.",
                         flags, snap.temperature_c, snap.vibration_g,
                         snap.voltage_v, snap.current_a);
            }
            break;
        }

        case CMD_GREETING: {
            char t_str[16], v_str[16];
            formatFloatOrNA(snap.temperature_c, (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) != 0, 1, t_str, sizeof(t_str));
            formatFloatOrNA(snap.voltage_v, (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) != 0, 2, v_str, sizeof(v_str));
            snprintf(ans, cap,
                     "Hello! BlackBox Edge AI v15.0 is online (Vehicle: %s%s, "
                     "Engine %sC, Batt %sV, MSE %.4f). "
                     "I run live sensors, 1,300-card offline AI (with typo-fix & natural chat), memory & tools. "
                     "Chat naturally or type 'menu'!",
                     blackboxSystemStatusToString(st.operating_status),
                     mode_tag,
                     t_str,
                     v_str,
                     ai.valid ? ai.mse : 0.0f);
            break;
        }

        case CMD_HOW_ARE_YOU: {
            char up_str[20];
            blackboxFormatUptime(blackboxGetUptimeMs(), up_str, sizeof(up_str));
            const AiWatchdogStatus wdg = aiWatchdogGetStatus();
            snprintf(ans, cap,
                     "Running smoothly on ESP32 (%s up)! AI watchdog is %s (%lu inferences). "
                     "Car status: %s (Grade=%s, Trend=%s). How can I help?",
                     up_str,
                     wdg.healthy ? "HEALTHY" : "FAULT",
                     static_cast<unsigned long>(st.total_inference_count),
                     blackboxSystemStatusToString(st.operating_status),
                     ai.valid ? aiGradeToString(ai.grade) : "N/A",
                     aiTrendToString(trend.direction));
            break;
        }

        case CMD_IDENTITY: {
            snprintf(ans, cap,
                     "I am BlackBox X-AI + NanoLM, 100%% offline on ESP32 (zero internet). "
                     "I run 5 live vehicle X-AI engines (%lu B) PLUS Neuro-Symbolic v5 (%u Huffman cards, "
                     "BM25+ CSR index, 128-bit SimHash & causal rules in %lu KB Flash). Ask 'what can you do' or any question!",
                     static_cast<unsigned long>(model.total_model_size_bytes),
                     static_cast<unsigned int>(nanoLmGetRagCardCount()),
                     static_cast<unsigned long>(nanoLmGetTotalFlashBytes() / 1024UL));
            break;
        }

        case CMD_EXPLAIN_AI_CONCEPTS: {
            snprintf(ans, cap,
                     "X-AI combines AE MSE (%.5f/%.5f thr), 8D Latent D^2 (%.2f/%.2f), "
                     "8-class Classifier (%s %.0f%%), CUSUM drift (%.4f), & Kalman TTF. "
                     "'calibrate start' runs TinyOL + Welford NVS adaptation!",
                     ai.valid ? ai.mse : 0.0f,
                     model.threshold,
                     ai.valid ? ai.latent_distance : 0.0f,
                     model.latent_threshold,
                     aiFaultClassToString(ai.predicted_fault),
                     ai.predicted_fault_conf * 100.0f,
                     trend.cusum_score);
            break;
        }

        case CMD_THANKS: {
            if (ai.valid && ai.raw_anomaly) {
                snprintf(ans, cap,
                         "You're welcome! Keep an eye on the active %s anomaly (%s) — "
                         "ask 'how to fix?' or 'is it safe to drive?' anytime.",
                         aiGradeToString(ai.grade),
                         aiFeatureIndexToName(ai.primary_error_feature));
            } else {
                snprintf(ans, cap,
                         "You're welcome! Vehicle status is %s. Let me know if you need "
                         "sensor readings, a full car report, or calibration.",
                         blackboxSystemStatusToString(st.operating_status));
            }
            break;
        }

        case CMD_GOODBYE: {
            snprintf(ans, cap,
                     "Drive safely! BlackBox will keep monitoring all %u/5 sensors and logging "
                     "any events to NVS even offline. Current status: %s.",
                     static_cast<unsigned int>(countValidFeatures(snap)),
                     blackboxSystemStatusToString(st.operating_status));
            break;
        }

        case CMD_CAR_GENERAL_CHECK: {
            char t_str[16], vib_str[16], v_str[16], c_str[16];
            formatFloatOrNA(snap.temperature_c, (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) != 0, 1, t_str, sizeof(t_str));
            formatFloatOrNA(snap.vibration_g, (snap.valid_flags & SENSOR_FLAG_VIB_VALID) != 0, 3, vib_str, sizeof(vib_str));
            formatFloatOrNA(snap.voltage_v, (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) != 0, 2, v_str, sizeof(v_str));
            formatFloatOrNA(snap.current_a, (snap.valid_flags & SENSOR_FLAG_CURR_VALID) != 0, 2, c_str, sizeof(c_str));
            snprintf(ans, cap,
                     "Car check%s: %s (Grade=%s, Score=%.1f/10, Trend=%s). "
                     "Engine=%sC, Vib=%sg, Batt=%sV, Curr=%sA. %s",
                     mode_tag,
                     blackboxSystemStatusToString(st.operating_status),
                     ai.valid ? aiGradeToString(ai.grade) : "N/A",
                     ai.valid ? ai.severity_score : 0.0f,
                     aiTrendToString(trend.direction),
                     t_str, vib_str, v_str, c_str,
                     (ai.valid && ai.raw_anomaly) ? "Ask 'what is wrong?' for details." : "All monitored systems look good.");
            break;
        }

        case CMD_GET_PROGNOSIS: {
            const PrognosisReport& p = ai.prognosis;
            if (!p.valid) {
                snprintf(ans, cap, "Kalman prognostics warming up — wait a few cycles.");
            } else if (!isnan(p.ttf_min_sec)) {
                snprintf(ans, cap,
                         "Kalman Prognosis (%s): dT=%+.2f C/s, dV=%+.3f V/s, dVib=%+.3f g/s. "
                         "%s %.0fs until critical limit on %s!",
                         p.imminent_warning ? "WARNING" : "MONITOR",
                         p.temp_vel_c_s, p.volt_vel_v_s, p.vib_vel_g_s,
                         (p.ttf_min_sec <= 0.0f) ? "LIMIT REACHED:" : "Est.",
                         p.ttf_min_sec,
                         p.limiting_domain ? p.limiting_domain : "sensor");
            } else {
                snprintf(ans, cap,
                         "Kalman Prognosis: TRAJECTORY SAFE. Velocities: Temp %+.3f C/s, "
                         "Volt %+.3f V/s, Vib %+.4f g/s. No threshold crossing predicted.",
                         p.temp_vel_c_s, p.volt_vel_v_s, p.vib_vel_g_s);
            }
            break;
        }

        case CMD_GET_CLASSIFIER: {
            if (!ai.valid) {
                out_response->valid = false;
                snprintf(ans, cap, "No valid inference yet for fault classification.");
            } else {
                // Find runner-up class
                int top1 = static_cast<int>(ai.predicted_fault);
                int top2 = (top1 == 0) ? 1 : 0;
                for (int c = 0; c < AI_FAULT_CLASS_COUNT; ++c) {
                    if (c != top1 && ai.class_probs[c] > ai.class_probs[top2]) top2 = c;
                }
                snprintf(ans, cap,
                         "X-AI Ensemble: #1 %s (%.1f%%), #2 %s (%.1f%%) | "
                         "AE MSE=%.5f LatentD2=%.2f/%.2f Ensemble=%.2f.",
                         aiFaultClassToString(ai.predicted_fault),
                         ai.predicted_fault_conf * 100.0f,
                         aiFaultClassToString(static_cast<FaultClassId>(top2)),
                         ai.class_probs[top2] * 100.0f,
                         ai.mse, ai.latent_distance, model.latent_threshold, ai.ensemble_score);
            }
            break;
        }

        case CMD_GET_MEMORY_INFO: {
            const uint32_t sk_used   = ESP.getSketchSize();
            const uint32_t sk_free   = ESP.getFreeSketchSpace();
            const uint32_t heap_free = ESP.getFreeHeap();
            snprintf(ans, cap,
                     "ESP32 Storage: Sketch %lu KB used, %lu KB free. "
                     "5-Engine X-AI=%lu B | NanoLM=%lu KB Flash (RAG %lu KB + GPT %lu KB) & %lu KB SRAM | "
                     "Free Heap=%lu KB.",
                     static_cast<unsigned long>(sk_used / 1024UL),
                     static_cast<unsigned long>(sk_free / 1024UL),
                     static_cast<unsigned long>(model.total_model_size_bytes),
                     static_cast<unsigned long>(nanoLmGetTotalFlashBytes() / 1024UL),
                     static_cast<unsigned long>(nanoLmGetRagFlashBytes() / 1024UL),
                     static_cast<unsigned long>(nanoLmGetGptFlashBytes() / 1024UL),
                     static_cast<unsigned long>(nanoLmGetSramBytes() / 1024UL),
                     static_cast<unsigned long>(heap_free / 1024UL));
            break;
        }

        case CMD_RUN_BENCHMARK: {
            const AiBenchmarkResult bm = aiInferenceRunBenchmark(200U);
            const NanoLmBenchmark   lm = nanoLmRunBenchmark();
            snprintf(ans, cap,
                     "Benchmark @ %lu MHz | 5-Engine X-AI: %lu us/inf (%.0f inf/s, %lu B) | "
                     "NanoEmbed-RAG: %lu us/query (%u cards) | NanoGPT-MQA: %.1f tok/s (%lu KB Flash, %lu KB SRAM).",
                     static_cast<unsigned long>(ESP.getCpuFreqMHz()),
                     static_cast<unsigned long>(bm.avg_us),
                     bm.inf_per_sec,
                     static_cast<unsigned long>(bm.total_model_bytes),
                     static_cast<unsigned long>(lm.rag_avg_us),
                     static_cast<unsigned int>(lm.rag_cards),
                     lm.gpt_tok_per_sec,
                     static_cast<unsigned long>(lm.total_flash_bytes / 1024UL),
                     static_cast<unsigned long>(lm.sram_bytes / 1024UL));
            break;
        }

        case CMD_AI_CAPABILITIES: {
            snprintf(ans, cap,
                     "BlackBox Neuro-Symbolic AI v15.0 (100%% offline ESP32, 0 B heap): "
                     "[1] 5-Sensor ECU AI (AE MSE, 8D Mahalanobis, 8-class fault, Kalman TTF) | "
                     "[2] 28-Rule Causal Car Expert | "
                     "[3] %u-Card Huffman Vault + 8,025-word Phonetic+Typo Brain | "
                     "[4] Deep Natural Chat, 4 AI Modes, NVS Memory, Tools & Math. "
                     "Type 'menu' or 'demo' for exact commands!",
                     static_cast<unsigned int>(nanoLmGetRagCardCount()));
            break;
        }

        case CMD_NANOGPT_CHAT: {
            const char* sub = stripPrefixCI(raw_question, "gpt ");
            if (!sub) sub = stripPrefixCI(raw_question, "nanogpt ");
            if (!sub) sub = stripPrefixCI(raw_question, "ask gpt ");
            if (!sub) sub = stripPrefixCI(raw_question, "generate ");
            if (!sub) sub = raw_question;

            char prompt[160];
            snprintf(prompt, sizeof(prompt), "Q: %.120s\nA:", sub);
            char gen_buf[340];
            const NanoGptResult g = nanoGptGenerate(prompt, gen_buf, sizeof(gen_buf), 0U, 1.12f, true);
            if (g.success) {
                snprintf(ans, cap, "[NanoGPT %.1f tok/s] %s", g.tokens_per_sec, gen_buf);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "NanoGPT-MQA could not generate a reply for that prompt.");
            }
            break;
        }

        case CMD_NANORAG_QUERY: {
            const char* sub = stripPrefixCI(raw_question, "rag ");
            if (!sub) sub = stripPrefixCI(raw_question, "knowledge ");
            if (!sub) sub = raw_question;

            char rag_buf[396];
            const NanoRagResult r = nanoRagQuery(sub, rag_buf, sizeof(rag_buf));
            if (rag_buf[0] != '\0') {
                snprintf(ans, cap, "[NanoRAG|%.16s|%.0f%%] %.380s",
                         r.domain, r.similarity * 100.0f, rag_buf);
            } else {
                out_response->valid = false;
                snprintf(ans, cap, "NanoEmbed-RAG found no matching knowledge card.");
            }
            break;
        }

        case CMD_CALCULATOR: {
            if (!tryEvaluateMathOrUnit(raw_question, ans, cap)) {
                out_response->valid = false;
                snprintf(ans, cap, "Could not evaluate math expression. Try '384 * 29', 'sqrt(144)', or '100 c to f'.");
            }
            break;
        }

        case CMD_HELP: {
            snprintf(ans, cap,
                     "BLACKBOX AI v15.0 HUB: "
                     "[1] CAR & SENSORS: Live ECU & OBD ('menu sensors') | "
                     "[2] OFFLINE AI: 1300+ Cards & Typos ('menu topics') | "
                     "[3] GENERAL CHAT: Modes, Advice & Talk ('menu chat') | "
                     "[4] ENG TOOLS: Ohms, Subnet, Quad ('menu tools') | "
                     "[5] LEARN & MEM: Permanent NVS ('my profile') | "
                     "[6] EXTRAS: Flashcards & Games ('menu games')");
            break;
        }

        case CMD_NANOLM_GENERAL:
        case CMD_UNKNOWN:
        default: {
            char lm_buf[ASSISTANT_MAX_ANSWER_LEN];
            const NanoLmResult lm = nanoLmAnswer(raw_question, lm_buf, sizeof(lm_buf));
            if (lm.valid && lm_buf[0] != '\0') {
                out_response->command = CMD_NANOLM_GENERAL;
                out_response->valid   = true;
                snprintf(ans, cap, "%s", lm_buf);
            } else {
                out_response->valid = false;
                char t_str[16], v_str[16];
                formatFloatOrNA(snap.temperature_c, (snap.valid_flags & SENSOR_FLAG_TEMP_VALID) != 0, 1, t_str, sizeof(t_str));
                formatFloatOrNA(snap.voltage_v, (snap.valid_flags & SENSOR_FLAG_VOLT_VALID) != 0, 2, v_str, sizeof(v_str));
                snprintf(ans, cap,
                         "Live car summary: %s (Temp=%sC, Batt=%sV, MSE=%.4f). "
                         "Ask any general question, 'what can you do', 'gpt <prompt>', or 'help'.",
                         blackboxSystemStatusToString(st.operating_status),
                         t_str,
                         v_str,
                         ai.valid ? ai.mse : 0.0f);
            }
            break;
        }
    }
}

// ============================================================================
// STRING HELPERS
// ============================================================================

const char* assistantCommandToString(AssistantCommand cmd) {
    switch (cmd) {
        case CMD_GET_TEMPERATURE:      return "GET_TEMPERATURE";
        case CMD_GET_VIBRATION:        return "GET_VIBRATION";
        case CMD_GET_VOLTAGE:          return "GET_VOLTAGE";
        case CMD_GET_CURRENT:          return "GET_CURRENT";
        case CMD_GET_POWER:            return "GET_POWER";
        case CMD_GET_ACCEL_MAG:        return "GET_ACCEL_MAG";
        case CMD_GET_STATUS:           return "GET_STATUS";
        case CMD_GET_AI_STATUS:        return "GET_AI_STATUS";
        case CMD_GET_THRESHOLD:        return "GET_THRESHOLD";
        case CMD_GET_CONFIDENCE:       return "GET_CONFIDENCE";
        case CMD_GET_SEVERITY:         return "GET_SEVERITY";
        case CMD_GET_GRADE:            return "GET_GRADE";
        case CMD_GET_TREND:            return "GET_TREND";
        case CMD_GET_FEATURE_ERRORS:   return "GET_FEATURE_ERRORS";
        case CMD_GET_OUT_OF_RANGE:     return "GET_OUT_OF_RANGE";
        case CMD_EXPLAIN_LAST_ANOMALY: return "EXPLAIN_LAST_ANOMALY";
        case CMD_GET_LAST_ANOMALY:     return "GET_LAST_ANOMALY";
        case CMD_GET_ANOMALY_COUNT:    return "GET_ANOMALY_COUNT";
        case CMD_GET_RECENT_EVENTS:    return "GET_RECENT_EVENTS";
        case CMD_GET_SENSOR_HEALTH:    return "GET_SENSOR_HEALTH";
        case CMD_GET_UPTIME:           return "GET_UPTIME";
        case CMD_GET_BOOT_COUNT:       return "GET_BOOT_COUNT";
        case CMD_GET_BLE_STATUS:       return "GET_BLE_STATUS";
        case CMD_GET_MODEL_STATUS:     return "GET_MODEL_STATUS";
        case CMD_RUN_DIAGNOSTICS:      return "RUN_DIAGNOSTICS";
        case CMD_START_CALIBRATION:      return "START_CALIBRATION";
        case CMD_ABORT_CALIBRATION:      return "ABORT_CALIBRATION";
        case CMD_GET_CALIBRATION_STATUS: return "GET_CALIBRATION_STATUS";
        case CMD_CAR_IS_IT_SAFE_TO_DRIVE:  return "CAR_IS_IT_SAFE_TO_DRIVE";
        case CMD_CAR_WHAT_IS_WRONG:        return "CAR_WHAT_IS_WRONG";
        case CMD_CAR_HOW_TO_FIX:           return "CAR_HOW_TO_FIX";
        case CMD_CAR_ENGINE_TEMP:          return "CAR_ENGINE_TEMP";
        case CMD_CAR_BATTERY:              return "CAR_BATTERY";
        case CMD_CAR_VIBRATION:            return "CAR_VIBRATION";
        case CMD_CAR_ELECTRICAL:           return "CAR_ELECTRICAL";
        case CMD_CAR_FAULT_HISTORY:        return "CAR_FAULT_HISTORY";
        case CMD_CAR_URGENCY:              return "CAR_URGENCY";
        case CMD_CAR_FULL_REPORT:          return "CAR_FULL_REPORT";
        case CMD_GET_WATCHDOG_STATUS:      return "GET_WATCHDOG_STATUS";
        case CMD_GET_FUSION_STATE:         return "GET_FUSION_STATE";
        case CMD_GREETING:                 return "GREETING";
        case CMD_HOW_ARE_YOU:              return "HOW_ARE_YOU";
        case CMD_IDENTITY:                 return "IDENTITY";
        case CMD_EXPLAIN_AI_CONCEPTS:      return "EXPLAIN_AI_CONCEPTS";
        case CMD_THANKS:                   return "THANKS";
        case CMD_GOODBYE:                  return "GOODBYE";
        case CMD_CAR_GENERAL_CHECK:        return "CAR_GENERAL_CHECK";
        case CMD_GET_PROGNOSIS:            return "GET_PROGNOSIS";
        case CMD_GET_CLASSIFIER:           return "GET_CLASSIFIER";
        case CMD_GET_MEMORY_INFO:          return "GET_MEMORY_INFO";
        case CMD_RUN_BENCHMARK:            return "RUN_BENCHMARK";
        case CMD_AI_CAPABILITIES:          return "AI_CAPABILITIES";
        case CMD_NANOGPT_CHAT:             return "NANOGPT_CHAT";
        case CMD_NANORAG_QUERY:            return "NANORAG_QUERY";
        case CMD_NANOLM_GENERAL:           return "NANOLM_GENERAL";
        case CMD_CALCULATOR:               return "CALCULATOR";
        case CMD_HELP:                     return "HELP";
        default:                           return "UNKNOWN";
    }
}

uint32_t assistantGetLastParseTimeUs() {
    return g_last_parse_time_us;
}

void assistantResetContext() {
    memset(g_ctx_ring, 0, sizeof(g_ctx_ring));
    g_ctx_head  = 0U;
    g_ctx_count = 0U;
}
