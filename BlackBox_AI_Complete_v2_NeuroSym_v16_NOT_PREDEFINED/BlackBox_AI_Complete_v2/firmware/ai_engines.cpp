#include "ai_engines.h"
#include "q20_database.h"

#include <cstring>

namespace {

uint32_t g_rng_state = 0x9E3779B9u;

inline uint32_t xorshift32_step(uint32_t& state) {
    if (state == 0u) {
        state = 0xA3C59AC3u;
    }
    uint32_t x = state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state = x;
    return x;
}

inline uint8_t argmax3(const uint8_t counts[3], uint32_t tie_rng, bool& has_signal) {
    uint8_t max_v = counts[0];
    if (counts[1] > max_v) max_v = counts[1];
    if (counts[2] > max_v) max_v = counts[2];
    if (max_v == 0u) {
        has_signal = false;
        return static_cast<uint8_t>(tie_rng % 3u);
    }
    has_signal = true;
    uint8_t tied[3];
    uint8_t n = 0;
    for (uint8_t m = 0; m < 3u; ++m) {
        if (counts[m] == max_v) {
            tied[n++] = m;
        }
    }
    return tied[tie_rng % n];
}

inline void decay_row3(uint8_t row[3]) {
    row[0] = static_cast<uint8_t>((row[0] + 1u) >> 1);
    row[1] = static_cast<uint8_t>((row[1] + 1u) >> 1);
    row[2] = static_cast<uint8_t>((row[2] + 1u) >> 1);
}

inline void init_q20_cands(uint64_t cands[Q20Engine::kWords]) {
    for (uint8_t w = 0; w < Q20Engine::kWords; ++w) {
        const uint16_t base = static_cast<uint16_t>(w) * 64u;
        if (base + 64u <= kQ20ItemCount) {
            cands[w] = ~0ULL;
        } else if (base < kQ20ItemCount) {
            const uint8_t rem = static_cast<uint8_t>(kQ20ItemCount - base);
            cands[w] = (1ULL << rem) - 1ULL;
        } else {
            cands[w] = 0ULL;
        }
    }
}

}  // namespace

// -----------------------------------------------------------------------------
// Global RNG
// -----------------------------------------------------------------------------

void rng_seed(uint32_t hw_entropy, uint32_t micros_now) {
    uint32_t z = hw_entropy ^ (micros_now * 2654435761u) ^ 0x9E3779B9u;
    z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
    z = (z ^ (z >> 13)) * 0xC2B2AE35u;
    z = z ^ (z >> 16);
    g_rng_state = (z != 0u) ? z : 0x6D2B79F5u;
}

uint32_t rng_next() {
    return xorshift32_step(g_rng_state);
}

// -----------------------------------------------------------------------------
// Q20 Engine (500-item x 64-attribute Info-Gain + Undo)
// -----------------------------------------------------------------------------

void Q20Engine::reset() {
    init_q20_cands(cands);
    asked_mask = 0ULL;
    turn       = 0u;
    std::memset(hist_q, 0, sizeof(hist_q));
    std::memset(hist_ans, 0, sizeof(hist_ans));
}

uint16_t Q20Engine::countCandidates() const {
    uint16_t total = 0u;
    for (uint8_t w = 0; w < kWords; ++w) {
        total = static_cast<uint16_t>(total + __builtin_popcountll(cands[w]));
    }
    return total;
}

int16_t Q20Engine::firstCandidate() const {
    for (uint8_t w = 0; w < kWords; ++w) {
        if (cands[w] != 0ULL) {
            const int bit = __builtin_ctzll(cands[w]);
            return static_cast<int16_t>((static_cast<uint16_t>(w) << 6) | static_cast<uint16_t>(bit));
        }
    }
    return -1;
}

const char* Q20Engine::itemName(int16_t idx) {
    if (idx < 0 || static_cast<uint16_t>(idx) >= kQ20ItemCount) {
        return "mystery";
    }
    return kItemNames[idx];
}

const char* Q20Engine::questionText(uint8_t attr_idx) {
    if (attr_idx >= kQ20AttrCount) {
        return "Is it something everyday?";
    }
    return kAttrQuestions[attr_idx];
}

int8_t Q20Engine::pickBestQuestion() const {
    const uint16_t total = countCandidates();
    if (total <= 1u || turn >= kMaxTurns) {
        return -1;
    }

    int8_t   best_attr = -1;
    uint16_t best_diff = 0xFFFFu;

    for (uint8_t a = 0; a < kQ20AttrCount; ++a) {
        if ((asked_mask >> a) & 1ULL) {
            continue;
        }
        uint16_t n_yes = 0u;
        for (uint8_t w = 0; w < kWords; ++w) {
            n_yes = static_cast<uint16_t>(n_yes + __builtin_popcountll(cands[w] & kAttrYesMask[a][w]));
        }
        const uint16_t n_no = static_cast<uint16_t>(total - n_yes);
        if (n_yes == 0u || n_no == 0u) {
            continue;
        }
        const uint16_t diff = (n_yes >= n_no) ? static_cast<uint16_t>(n_yes - n_no)
                                              : static_cast<uint16_t>(n_no - n_yes);
        if (diff < best_diff) {
            best_diff = diff;
            best_attr = static_cast<int8_t>(a);
            if (best_diff <= 1u) {
                break;
            }
        }
    }
    return best_attr;
}

void Q20Engine::applyAnswer(uint8_t q, int8_t ans) {
    if (q >= kQ20AttrCount || turn >= kMaxTurns) {
        return;
    }
    hist_q[turn]   = q;
    hist_ans[turn] = ans;
    ++turn;
    asked_mask |= (1ULL << q);

    if (ans > 0) {
        for (uint8_t w = 0; w < kWords; ++w) {
            cands[w] &= kAttrYesMask[q][w];
        }
    } else if (ans < 0) {
        for (uint8_t w = 0; w < kWords; ++w) {
            cands[w] &= ~kAttrYesMask[q][w];
        }
    }
}

bool Q20Engine::undo() {
    if (turn == 0u) {
        return false;
    }
    --turn;
    init_q20_cands(cands);
    asked_mask = 0ULL;

    for (uint8_t t = 0; t < turn; ++t) {
        const uint8_t q   = hist_q[t];
        const int8_t  ans = hist_ans[t];
        if (q >= kQ20AttrCount) {
            continue;
        }
        asked_mask |= (1ULL << q);
        if (ans > 0) {
            for (uint8_t w = 0; w < kWords; ++w) {
                cands[w] &= kAttrYesMask[q][w];
            }
        } else if (ans < 0) {
            for (uint8_t w = 0; w < kWords; ++w) {
                cands[w] &= ~kAttrYesMask[q][w];
            }
        }
    }
    return true;
}

// -----------------------------------------------------------------------------
// Rock Paper Scissors Ensemble (Order 1/2/3 Markov + Chaos Override)
// -----------------------------------------------------------------------------

void RpsEnsemble::reset() {
    std::memset(m1, 0, sizeof(m1));
    std::memset(m2, 0, sizeof(m2));
    std::memset(m3, 0, sizeof(m3));
    hist[0] = hist[1] = hist[2] = 0u;
    score[0] = score[1] = score[2] = 1u;
    last_pred[0] = last_pred[1] = last_pred[2] = 0u;
    chaos_left  = 0u;
    hist_len    = 0u;
    loss_streak = 0u;
}

uint8_t RpsEnsemble::predictUser(uint32_t rng_seed_val, bool& is_chaos) {
    uint32_t local_rng = (rng_seed_val != 0u) ? rng_seed_val : rng_next();
    uint32_t r0 = xorshift32_step(local_rng);

    bool sig1 = false, sig2 = false, sig3 = false;
    last_pred[0] = (hist_len >= 1u) ? argmax3(m1[hist[0]], r0, sig1) : static_cast<uint8_t>(r0 % 3u);
    last_pred[1] = (hist_len >= 2u) ? argmax3(m2[hist[1] * 3u + hist[0]], xorshift32_step(local_rng), sig2)
                                    : last_pred[0];
    last_pred[2] = (hist_len >= 3u)
                       ? argmax3(m3[hist[2] * 9u + hist[1] * 3u + hist[0]], xorshift32_step(local_rng), sig3)
                       : last_pred[1];

    if (chaos_left > 0u) {
        --chaos_left;
        is_chaos = true;
        return static_cast<uint8_t>(xorshift32_step(local_rng) % 3u);
    }

    is_chaos = false;
    if (!sig1 && !sig2 && !sig3) {
        return static_cast<uint8_t>(xorshift32_step(local_rng) % 3u);
    }

    uint16_t votes[3] = {0u, 0u, 0u};
    if (sig1) votes[last_pred[0]] = static_cast<uint16_t>(votes[last_pred[0]] + score[0]);
    if (sig2) votes[last_pred[1]] = static_cast<uint16_t>(votes[last_pred[1]] + static_cast<uint16_t>(score[1]) * 2u);
    if (sig3) votes[last_pred[2]] = static_cast<uint16_t>(votes[last_pred[2]] + static_cast<uint16_t>(score[2]) * 3u);

    uint8_t best_m = 0u;
    if (votes[1] > votes[best_m]) best_m = 1u;
    if (votes[2] > votes[best_m]) best_m = 2u;
    return best_m;
}

void RpsEnsemble::observe(uint8_t user_move) {
    if (user_move >= 3u) {
        return;
    }

    if (hist_len >= 1u) {
        bool any_hit = false;
        for (uint8_t k = 0; k < 3u; ++k) {
            if (last_pred[k] == user_move) {
                any_hit = true;
                if (score[k] < 250u) {
                    ++score[k];
                } else {
                    score[0] = static_cast<uint8_t>((score[0] >> 1) + 1u);
                    score[1] = static_cast<uint8_t>((score[1] >> 1) + 1u);
                    score[2] = static_cast<uint8_t>((score[2] >> 1) + 1u);
                }
            }
        }
        if (any_hit) {
            loss_streak = 0u;
        } else {
            ++loss_streak;
            if (loss_streak >= 3u) {
                chaos_left  = 2u;
                loss_streak = 0u;
            }
        }
    }

    if (hist_len >= 1u) {
        uint8_t* row1 = m1[hist[0]];
        if (++row1[user_move] >= 250u) decay_row3(row1);
    }
    if (hist_len >= 2u) {
        uint8_t* row2 = m2[hist[1] * 3u + hist[0]];
        if (++row2[user_move] >= 250u) decay_row3(row2);
    }
    if (hist_len >= 3u) {
        uint8_t* row3 = m3[hist[2] * 9u + hist[1] * 3u + hist[0]];
        if (++row3[user_move] >= 250u) decay_row3(row3);
    }

    hist[2] = hist[1];
    hist[1] = hist[0];
    hist[0] = user_move;
    if (hist_len < 3u) {
        ++hist_len;
    }
}

// -----------------------------------------------------------------------------
// Blackjack Deck (52-Card Fisher-Yates)
// -----------------------------------------------------------------------------

void BjDeck::shuffle(uint32_t& rng_state) {
    for (uint8_t i = 0; i < 52u; ++i) {
        cards[i] = i;
    }
    for (uint8_t i = 51u; i > 0u; --i) {
        const uint8_t j   = static_cast<uint8_t>(xorshift32_step(rng_state) % (static_cast<uint32_t>(i) + 1u));
        const uint8_t tmp = cards[i];
        cards[i]          = cards[j];
        cards[j]          = tmp;
    }
    top = 0u;
}

uint8_t BjDeck::draw(uint32_t& rng_state) {
    if (top >= 52u) {
        shuffle(rng_state);
    }
    return cards[top++];
}

uint8_t BjDeck::rankOf(uint8_t c) {
    return static_cast<uint8_t>((c % 13u) + 1u);
}

char BjDeck::suitChar(uint8_t c) {
    static const char kSuits[4] = {'S', 'H', 'D', 'C'};
    return kSuits[(c / 13u) & 3u];
}
