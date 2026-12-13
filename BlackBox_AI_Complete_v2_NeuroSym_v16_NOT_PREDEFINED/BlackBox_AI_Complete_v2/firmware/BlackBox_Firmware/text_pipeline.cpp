#include "ai_engines.h"

#include <cstring>

// Existing firmware bounded Damerau-Levenshtein in assistant_engine.cpp
extern uint8_t damerauBounded(const char* a, const char* b, uint8_t max_edits);

namespace {

static constexpr size_t kHudMaxChars = 394u;  // Strictly < 395 chars

struct SlangEntry {
    const char* from;
    const char* to;
};

static const SlangEntry kSlangTable[] = {
    {"u",      "you"},
    {"ur",     "your"},
    {"r",      "are"},
    {"wht",    "what"},
    {"wat",    "what"},
    {"hott",   "hot"},
    {"rite",   "right"},
    {"thx",    "thanks"},
    {"ty",     "thanks"},
    {"pls",    "please"},
    {"plz",    "please"},
    {"btw",    "by the way"},
    {"idk",    "i do not know"},
    {"rn",     "right now"},
    {"kya",    "what"},
    {"bor",    "bored"},
    {"sahi",   "good"},
    {"stoppd", "stopped"},
};

static constexpr size_t kSlangCount = sizeof(kSlangTable) / sizeof(kSlangTable[0]);

static const char* const kVocabList[] = {
    "engine",     "coolant",   "battery",    "voltage",    "alternator",
    "thermostat", "radiator",  "sensor",     "throttle",   "vacuum",
    "ignition",   "misfire",   "overheat",   "temperature","pressure",
    "diagnostic", "status",    "report",     "safety",     "docker",
    "kalman",     "filter",    "firmware",   "bluetooth",  "offline",
    "riddle",     "scramble",  "blackjack",  "questions",  "flashcards",
    "surprise",   "weather",   "football",   "cricket",    "stopped",
    "highway",    "stressed",  "anxious",    "exhausted",  "breathe",
};

static constexpr size_t kVocabCount = sizeof(kVocabList) / sizeof(kVocabList[0]);

static const char* const kOpeners[3][4] = {
    // Casual
    {
        "All good here! ",
        "Right on cue! ",
        "Fresh silicon energy! ",
        "Locked in! ",
    },
    // Tech
    {
        "Telemetry check: ",
        "Diagnostic read: ",
        "Quick breakdown: ",
        "System note: ",
    },
    // Emotional (strictly warm, zero humor/taunts)
    {
        "That sounds heavy. ",
        "I'm right here offline. ",
        "Take a slow breath. ",
        "Zero judgment here. ",
    },
};

static const char* const kChips[3][4] = {
    // Casual
    {
        " ('talk to me')",
        " ('surprise me')",
        " ('riddle')",
        " ('20q')",
    },
    // Tech
    {
        " ('car status')",
        " ('sensor fusion')",
        " ('full report')",
        " ('how to fix')",
    },
    // Emotional
    {
        " ('vent')",
        " ('breathe')",
        " ('calm')",
        " ('deep breath')",
    },
};

uint8_t g_last_opener_idx[3] = {3u, 3u, 3u};
uint8_t g_last_chip_idx[3]   = {3u, 3u, 3u};

inline bool is_ascii_alpha_num(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '\'';
}

inline char to_lower_ascii(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
}

const char* resolve_token(const char* tok, size_t tok_len) {
    for (size_t i = 0; i < kSlangCount; ++i) {
        if (std::strcmp(tok, kSlangTable[i].from) == 0) {
            return kSlangTable[i].to;
        }
    }

    if (tok_len < 4u) {
        return tok;
    }

    for (size_t i = 0; i < kVocabCount; ++i) {
        if (std::strcmp(tok, kVocabList[i]) == 0) {
            return tok;
        }
    }

    const uint8_t max_d  = (tok_len <= 5u) ? 1u : 2u;
    uint8_t       best_d = static_cast<uint8_t>(max_d + 1u);
    const char*   best_w = nullptr;
    bool          tied   = false;

    for (size_t i = 0; i < kVocabCount; ++i) {
        const char*  cand = kVocabList[i];
        const size_t clen = std::strlen(cand);
        const size_t diff = (tok_len > clen) ? (tok_len - clen) : (clen - tok_len);
        if (diff > max_d) {
            continue;
        }
        const uint8_t d = damerauBounded(tok, cand, max_d);
        if (d < best_d) {
            best_d = d;
            best_w = cand;
            tied   = false;
        } else if (d == best_d && best_w != nullptr) {
            tied = true;
        }
    }

    return (best_w != nullptr && best_d <= max_d && !tied) ? best_w : tok;
}

inline size_t append_ascii(char* dst, size_t pos, size_t limit, const char* src) {
    if (src == nullptr) {
        return pos;
    }
    while (*src != '\0' && pos < limit) {
        const unsigned char uc = static_cast<unsigned char>(*src++);
        if (uc >= 32u && uc <= 126u) {
            dst[pos++] = static_cast<char>(uc);
        }
    }
    return pos;
}

}  // namespace

// -----------------------------------------------------------------------------
// A. Typo & Slang Normalizer
// -----------------------------------------------------------------------------

void normalize_input(const char* raw, char* out, size_t max_len) {
    if (out == nullptr || max_len == 0u) {
        return;
    }
    out[0] = '\0';
    if (raw == nullptr || max_len == 1u) {
        return;
    }

    const size_t limit = max_len - 1u;
    size_t       opos  = 0u;
    char         tok[32];
    size_t       tlen  = 0u;

    auto flush_token = [&]() {
        if (tlen == 0u) {
            return;
        }
        tok[tlen] = '\0';
        const char* resolved = resolve_token(tok, tlen);
        if (opos > 0u && opos < limit) {
            out[opos++] = ' ';
        }
        opos = append_ascii(out, opos, limit, resolved);
        tlen = 0u;
    };

    for (const char* p = raw; *p != '\0' && opos < limit; ++p) {
        const unsigned char uc = static_cast<unsigned char>(*p);
        if (uc < 32u || uc > 126u) {
            continue;
        }
        const char lc = to_lower_ascii(static_cast<char>(uc));
        if (is_ascii_alpha_num(lc)) {
            if (tlen + 1u < sizeof(tok)) {
                tok[tlen++] = lc;
            }
        } else {
            flush_token();
        }
    }
    flush_token();
    out[opos] = '\0';
}

// -----------------------------------------------------------------------------
// B. Chat Composer (3-Layer Engine)
// -----------------------------------------------------------------------------

size_t compose_chat(ChatRegister reg, int8_t mood, const char* body, char* out_buf, size_t max_len) {
    if (out_buf == nullptr || max_len == 0u) {
        return 0u;
    }
    out_buf[0] = '\0';
    if (max_len == 1u) {
        return 0u;
    }

    int8_t clamped_mood = mood;
    if (clamped_mood < -3) clamped_mood = -3;
    if (clamped_mood >  3) clamped_mood =  3;

    const uint8_t reg_idx = (clamped_mood < 0 || reg == ChatRegister::Emotional)
                                ? static_cast<uint8_t>(ChatRegister::Emotional)
                                : static_cast<uint8_t>(reg);

    uint8_t op_idx = static_cast<uint8_t>((rng_next() + static_cast<uint32_t>(clamped_mood + 3)) & 3u);
    if (op_idx == g_last_opener_idx[reg_idx]) {
        op_idx = static_cast<uint8_t>((op_idx + 1u) & 3u);
    }
    g_last_opener_idx[reg_idx] = op_idx;

    uint8_t ch_idx = static_cast<uint8_t>(rng_next() & 3u);
    if (ch_idx == g_last_chip_idx[reg_idx]) {
        ch_idx = static_cast<uint8_t>((ch_idx + 1u) & 3u);
    }
    g_last_chip_idx[reg_idx] = ch_idx;

    const char* opener = kOpeners[reg_idx][op_idx];
    const char* chip   = kChips[reg_idx][ch_idx];

    const size_t hard_cap = ((max_len - 1u) < kHudMaxChars) ? (max_len - 1u) : kHudMaxChars;
    const size_t chip_len = std::strlen(chip);
    const size_t body_cap = (hard_cap > chip_len) ? (hard_cap - chip_len) : 0u;

    size_t pos = 0u;
    pos = append_ascii(out_buf, pos, body_cap, opener);
    pos = append_ascii(out_buf, pos, body_cap, body);

    while (pos > 0u && out_buf[pos - 1u] == ' ') {
        --pos;
    }

    pos = append_ascii(out_buf, pos, hard_cap, chip);
    out_buf[pos] = '\0';
    return pos;
}

// -----------------------------------------------------------------------------
// C. HUD ASCII Guard
// -----------------------------------------------------------------------------

bool is_hud_safe(const char* s) {
    if (s == nullptr) {
        return false;
    }
    size_t len = 0u;
    while (s[len] != '\0') {
        const unsigned char uc = static_cast<unsigned char>(s[len]);
        if (uc < 32u || uc > 126u) {
            return false;
        }
        ++len;
        if (len >= 395u) {
            return false;
        }
    }
    return true;
}
