#pragma once

#include <cstddef>
#include <cstdint>

void     rng_seed(uint32_t hw_entropy, uint32_t micros_now);
uint32_t rng_next();

struct Q20Engine {
    static constexpr uint8_t kMaxTurns = 20;
    static constexpr uint8_t kWords    = 8;

    uint64_t cands[kWords];
    uint64_t asked_mask;
    uint8_t  hist_q[kMaxTurns];
    int8_t   hist_ans[kMaxTurns];
    uint8_t  turn;

    void     reset();
    int8_t   pickBestQuestion() const;
    void     applyAnswer(uint8_t q, int8_t ans);
    bool     undo();
    uint16_t countCandidates() const;
    int16_t  firstCandidate() const;

    static const char* itemName(int16_t idx);
    static const char* questionText(uint8_t attr_idx);
};

struct RpsEnsemble {
    uint8_t m1[3][3];
    uint8_t m2[9][3];
    uint8_t m3[27][3];
    uint8_t hist[3];
    uint8_t score[3];
    uint8_t chaos_left;
    uint8_t hist_len;
    uint8_t last_pred[3];
    uint8_t loss_streak;

    void    reset();
    uint8_t predictUser(uint32_t rng_seed_val, bool& is_chaos);
    void    observe(uint8_t user_move);
};

struct BjDeck {
    uint8_t cards[52];
    uint8_t top;

    void           shuffle(uint32_t& rng_state);
    uint8_t        draw(uint32_t& rng_state);
    static uint8_t rankOf(uint8_t c);
    static char    suitChar(uint8_t c);
};

enum class ChatRegister : uint8_t {
    Casual    = 0,
    Tech      = 1,
    Emotional = 2
};

void   normalize_input(const char* raw, char* out, size_t max_len);
size_t compose_chat(ChatRegister reg, int8_t mood, const char* body, char* out_buf, size_t max_len);
bool   is_hud_safe(const char* s);
