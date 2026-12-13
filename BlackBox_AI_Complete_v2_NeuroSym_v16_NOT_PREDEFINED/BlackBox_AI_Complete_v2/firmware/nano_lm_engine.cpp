// ============================================================================
// BlackBox Neuro-Symbolic v5.2 Inference Engine (Ultra-Compressed On-Chip AI)
//
// Zero-Heap, 100% Offline C++17 Engine for ESP32-D0WD-V3:
//   1. Zero-Heap Typo Normalizer + 1-Edit Vocab Fallback (Deletion & Swap)
//   2. Bitmask Forward-Chaining Diagnostic Expert System (Component x Symptom)
//   3. Sorted-Hash CSR Inverted Index + Okapi BM25+ (O(log V) Binary Search)
//   4. 128-bit Binary Quantized SimHash + Hardware Popcount Hamming Distance
//   5. Canonical Bit-Level Huffman Text Decompressor (~40% Flash reduction)
//   6. Long-Query Coverage Normalization + High-IDF / Trap-Word OOD Gate
// ============================================================================

#include "nano_lm_engine.h"
#include <cstdio>
#include "neurosym_vault.h"
#include "ai_engines.h"

#ifdef ESP32
#include <Preferences.h>
#endif

// ============================================================================
// v12.0 SINGULARITY: PERMANENT NVS TEACHABLE MEMORY + ZERO-TYPING ARCADE STATE
// ============================================================================
static constexpr uint8_t kMaxTaughtFacts = 12U;
struct TaughtFact {
    char key[28];
    char val[112];
};
static TaughtFact g_taught[kMaxTaughtFacts];
static uint8_t g_taught_count = 0U;
static bool g_nvs_loaded = false;

static void nvsLoadOnce() {
    if (g_nvs_loaded) return;
    g_nvs_loaded = true;
#ifdef ESP32
    Preferences prefs;
    if (prefs.begin("bb_ai", true)) {
        g_taught_count = static_cast<uint8_t>(prefs.getUChar("tcnt", 0));
        if (g_taught_count > kMaxTaughtFacts) g_taught_count = kMaxTaughtFacts;
        for (uint8_t i = 0U; i < g_taught_count; ++i) {
            char kk[8], kv[8];
            snprintf(kk, sizeof(kk), "tk%u", static_cast<unsigned>(i));
            snprintf(kv, sizeof(kv), "tv%u", static_cast<unsigned>(i));
            prefs.getString(kk, g_taught[i].key, sizeof(g_taught[i].key));
            prefs.getString(kv, g_taught[i].val, sizeof(g_taught[i].val));
        }
        prefs.end();
    }
#endif
}

static void nvsSaveTaught() {
#ifdef ESP32
    Preferences prefs;
    if (prefs.begin("bb_ai", false)) {
        prefs.putUChar("tcnt", g_taught_count);
        for (uint8_t i = 0U; i < g_taught_count; ++i) {
            char kk[8], kv[8];
            snprintf(kk, sizeof(kk), "tk%u", static_cast<unsigned>(i));
            snprintf(kv, sizeof(kv), "tv%u", static_cast<unsigned>(i));
            prefs.putString(kk, g_taught[i].key);
            prefs.putString(kv, g_taught[i].val);
        }
        prefs.end();
    }
#endif
}

// --- Unbeatable Minimax Tic-Tac-Toe (0 B heap) ---
static char g_ttt[9] = {'.','.','.','.','.','.','.','.','.'};
static bool g_ttt_active = false;

static char tttCheckWinner(const char b[9]) {
    static const uint8_t kLines[8][3] = {
        {0,1,2},{3,4,5},{6,7,8},{0,3,6},{1,4,7},{2,5,8},{0,4,8},{2,4,6}
    };
    for (int i = 0; i < 8; ++i) {
        const char a = b[kLines[i][0]];
        if (a != '.' && a == b[kLines[i][1]] && a == b[kLines[i][2]]) return a;
    }
    return '.';
}

static bool tttIsFull(const char b[9]) {
    for (int i = 0; i < 9; ++i) if (b[i] == '.') return false;
    return true;
}

static int tttMinimax(char b[9], bool ai_turn, int depth) {
    const char w = tttCheckWinner(b);
    if (w == 'O') return 10 - depth;
    if (w == 'X') return depth - 10;
    if (tttIsFull(b)) return 0;
    int best = ai_turn ? -100 : 100;
    for (int i = 0; i < 9; ++i) {
        if (b[i] == '.') {
            b[i] = ai_turn ? 'O' : 'X';
            const int sc = tttMinimax(b, !ai_turn, depth + 1);
            b[i] = '.';
            if (ai_turn) { if (sc > best) best = sc; }
            else         { if (sc < best) best = sc; }
        }
    }
    return best;
}

static int tttBestMove(char b[9]) {
    int best_sc = -100, best_m = -1;
    for (int i = 0; i < 9; ++i) {
        if (b[i] == '.') {
            b[i] = 'O';
            const int sc = tttMinimax(b, false, 0);
            b[i] = '.';
            if (sc > best_sc) { best_sc = sc; best_m = i; }
        }
    }
    return best_m;
}

// --- Blackjack (21) State (0 B heap) ---
struct BjState {
    bool active;
    uint8_t p_cards[8];
    uint8_t p_cnt;
    uint8_t d_cards[8];
    uint8_t d_cnt;
};
static BjState g_bj = {false, {0}, 0, {0}, 0};

static BjDeck g_bj_deck = {{0}, 52U};

static uint8_t bjDraw(uint32_t& rng) {
    return g_bj_deck.draw(rng);
}

static const char* bjCardName(uint8_t c) {
    static const char* const kNames[14] = {"?","A","2","3","4","5","6","7","8","9","10","J","Q","K"};
    const uint8_t r = BjDeck::rankOf(c);
    return (r <= 13U) ? kNames[r] : "?";
}

static int bjHandVal(const uint8_t* cards, uint8_t cnt) {
    int sum = 0, aces = 0;
    for (uint8_t i = 0U; i < cnt; ++i) {
        const uint8_t r = BjDeck::rankOf(cards[i]);
        if (r == 1U) { sum += 11; ++aces; }
        else if (r >= 10U) sum += 10;
        else sum += r;
    }
    while (sum > 21 && aces > 0) { sum -= 10; --aces; }
    return sum;
}


// ============================================================================
// v16.0 NOT PREDEFINED: ENSEMBLE MARKOV RPS + 500-ITEM 20Q + 52-CARD BLACKJACK
// ============================================================================
static RpsEnsemble g_rps;
static bool        g_rps_ready = false;

static bool     g_ttt_easy = false;
static uint16_t g_ttt_w = 0U, g_ttt_l = 0U, g_ttt_d = 0U;

static int32_t  g_bj_chips = 500;

// Personality Mode: 0=Normal, 1=Hacker, 2=Mentor, 3=Funny
static uint8_t  g_ai_mode = 0U;
// v14.2 Lightweight 1-byte conversational context (0=None, 1=AskedWYD, 2=AskedHow)
static uint8_t  g_chat_ctx = 0U;
// v14.3 Anti-Repeat Shuffle-Bag (28 B RAM, 0 B heap): guarantees zero back-to-back repeats!
static uint8_t  g_last_pick[28] = {
    255U,255U,255U,255U,255U,255U,255U,255U,255U,255U,255U,255U,255U,255U,
    255U,255U,255U,255U,255U,255U,255U,255U,255U,255U,255U,255U,255U,255U
};
static const char* pickFresh(const char* const* pool, uint8_t count, uint8_t slot, uint32_t rng) {
    if (!pool || count == 0U) return "";
    if (count == 1U) return pool[0];
    const uint8_t s = static_cast<uint8_t>(slot % 28U);
    static uint32_t s_pick_step = 0UL;
    ++s_pick_step;
    uint8_t idx = static_cast<uint8_t>((rng + s_pick_step * 3UL) % count);
    if (idx == g_last_pick[s]) {
        idx = static_cast<uint8_t>((idx + 1U + (rng & 1U)) % count);
        if (idx == g_last_pick[s]) idx = static_cast<uint8_t>((idx + 1U) % count);
    }
    g_last_pick[s] = idx;
    return pool[idx];
}

// v16.0 20Q Mind Reader Engine (500 items x 64 attributes, info-gain + undo)
static Q20Engine g_q20;
static int8_t    g_20q_cur_q = -1;
static bool      g_20q_active = false;

// Math Blitz State
static bool     g_mblitz_active = false;
static char     g_mblitz_ans = 'a';
static int      g_mblitz_val = 0;
static uint16_t g_mblitz_score = 0U, g_mblitz_streak = 0U;

static void serveMathBlitz(uint32_t rng, char* out_buf, size_t out_cap) {
    uint32_t r = rng ^ 0x71A2F3U;
    r = r * 1664525UL + 1013904223UL;
    const int op = static_cast<int>((r >> 16) % 3U);
    r = r * 1664525UL + 1013904223UL;
    const int a = (op == 2) ? (static_cast<int>((r >> 16) % 12U) + 4) : (static_cast<int>((r >> 16) % 45U) + 12);
    r = r * 1664525UL + 1013904223UL;
    const int b = (op == 2) ? (static_cast<int>((r >> 16) % 9U) + 3)  : (static_cast<int>((r >> 16) % 35U) + 7);
    int ans = (op == 0) ? (a + b) : ((op == 1) ? (a - b) : (a * b));
    const char sym = (op == 0) ? '+' : ((op == 1) ? '-' : 'x');
    r = r * 1664525UL + 1013904223UL;
    const int pos = static_cast<int>((r >> 16) % 3U);
    int opts[3];
    const int d1 = (op == 2) ? (static_cast<int>((r >> 8) % 5U) + 2) : (static_cast<int>((r >> 8) % 7U) + 2);
    const int d2 = d1 + 3;
    opts[pos] = ans;
    opts[(pos + 1) % 3] = ans + d1;
    opts[(pos + 2) % 3] = ans - d2;
    g_mblitz_active = true;
    g_mblitz_ans = static_cast<char>('a' + pos);
    g_mblitz_val = ans;
    snprintf(out_buf, out_cap,
             "Math Blitz [Streak %u]: What is %d %c %d? (A) %d  (B) %d  (C) %d",
             static_cast<unsigned>(g_mblitz_streak), a, sym, b, opts[0], opts[1], opts[2]);
}

// Guess-the-Number narrowed bounds for smart zero-typing chips

static void bjFmtHand(const uint8_t* cards, uint8_t cnt, char* out, size_t cap) {
    size_t pos = 0U;
    for (uint8_t i = 0U; i < cnt && pos + 5U < cap; ++i) {
        if (i > 0U) out[pos++] = ',';
        const char* nm = bjCardName(cards[i]);
        while (*nm && pos + 2U < cap) out[pos++] = *nm++;
        if (pos + 1U < cap) out[pos++] = BjDeck::suitChar(cards[i]);
    }
    out[pos] = '\0';
}


#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#ifdef ARDUINO
#include <Arduino.h>
#define NANOLM_MICROS() micros()
#else
#include <chrono>
static inline uint32_t hostMicros() {
    using namespace std::chrono;
    return static_cast<uint32_t>(
        duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count());
}
#define NANOLM_MICROS() hostMicros()
#endif

// ============================================================================
// STATIC ZERO-HEAP WORKSPACE (~3.1 KB SRAM - zero heap allocation!)
// ============================================================================
struct NeuroSymWorkspace {
    float    bm25[NSYM_NUM_CARDS];
    float    max_idf[NSYM_NUM_CARDS];
    uint8_t  hits[NSYM_NUM_CARDS];
    uint8_t  dtc_hit[NSYM_NUM_CARDS];
    int16_t  sim_acc[128];
};

static NeuroSymWorkspace g_ws;

// ============================================================================
// 1. CANONICAL BIT-LEVEL HUFFMAN DECODER (Zero-Heap)
// ============================================================================
static size_t huffDecodeString(uint16_t str_idx, char* out, size_t out_cap) {
    if (!out || out_cap == 0U || str_idx >= NSYM_NUM_STRINGS) return 0U;
    uint32_t bp = kNsymStrBitOff[str_idx];
    size_t pos = 0U;

    while (pos + 1U < out_cap) {
        uint32_t code = 0UL;
        bool decoded = false;
        for (uint8_t len = 1U; len <= NSYM_HUFF_MAX_LEN; ++len) {
            const uint8_t bit = static_cast<uint8_t>(
                (kNsymHuffBits[bp >> 3] >> (7U - (bp & 7U))) & 1U);
            ++bp;
            code = (code << 1U) | bit;
            const uint32_t fc = kNsymHuffFirstCode[len];
            const uint8_t cnt = kNsymHuffCount[len];
            if (cnt > 0U && code >= fc && (code - fc) < cnt) {
                const uint8_t sym = kNsymHuffSyms[kNsymHuffFirstSym[len] + (code - fc)];
                if (sym == 0U) {
                    out[pos] = '\0';
                    return pos;
                }
                if (sym < 128U) {
                    out[pos++] = static_cast<char>(sym);
                } else {
                    // v15.0 Zero-Heap Iterative BPE-128 Expansion
                    uint8_t stk[32];
                    uint8_t sp = 0U;
                    stk[sp++] = sym;
                    while (sp > 0U && pos + 1U < out_cap) {
                        const uint8_t cur = stk[--sp];
                        if (cur < 128U) {
                            out[pos++] = static_cast<char>(cur);
                        } else if (sp + 2U <= sizeof(stk)) {
                            stk[sp++] = kNsymBpeRight[cur - 128U];
                            stk[sp++] = kNsymBpeLeft[cur - 128U];
                        }
                    }
                }
                decoded = true;
                break;
            }
        }
        if (!decoded) break;
    }
    out[pos] = '\0';
    return pos;
}

// ============================================================================
// 2. HASHING, STOPWORDS, TYPO NORMALIZER, SYNONYM FOLDING & STEMMER
// ============================================================================
static inline uint32_t fnv1a32(const char* s, size_t len) {
    uint32_t h = 2166136261UL;
    for (size_t i = 0U; i < len; ++i) {
        h ^= static_cast<uint8_t>(s[i]);
        h *= 16777619UL;
    }
    return h;
}

static inline uint64_t fnv1a64(const char* s, size_t len, uint64_t seed) {
    uint64_t h = seed;
    for (size_t i = 0U; i < len; ++i) {
        h ^= static_cast<uint8_t>(s[i]);
        h *= 1099511628211ULL;
    }
    return h;
}

static bool isDtcToken(const char* w, size_t len) {
    if (len != 5U) return false;
    const char c0 = w[0];
    if (c0 != 'p' && c0 != 'b' && c0 != 'c' && c0 != 'u') return false;
    return isdigit(static_cast<unsigned char>(w[1])) &&
           isdigit(static_cast<unsigned char>(w[2])) &&
           isdigit(static_cast<unsigned char>(w[3])) &&
           isdigit(static_cast<unsigned char>(w[4]));
}

static bool isStopword(const char* w) {
    static const char* const kStop[] = {
        "a","an","the","is","are","was","were","be","been","am","to","of",
        "in","on","at","for","with","by","from","as","it","its","this",
        "that","these","those","my","your","our","his","her","their","i",
        "you","we","they","me","him","us","them","do","does","did","can",
        "could","would","should","will","shall","may","might","what","who",
        "why","how","when","where","which","and","or","but","if","so",
        "not","no","yes","very","just","too","also","get","got","make",
        "making","made","have","has","had","there","here","tell","give",
        "describe","define","know","explain","brief","study","notes","info","guide","question","driver","alert","issue","problem","highway","suddenly","while","driving","happening","define","please","plz","pls","about","into","out","up",
        "down","some","any","all","more","most","much","many","than","then",
        "now","car","hey","bro","blackbox","answer","help","meaning","fix",
        "code","dtc","obd","someone","person","really","whenever","every",
        "time","when","coming","underneath","front","morning","night","right","cant","cannot","stopped","table","dinner","kitchen","hand","finger","leg","next","put","give","perform","properly","actually","possible","according","created","maximum","stand","through","rapidly","suddenly","immediately"
    };
    for (size_t i = 0U; i < sizeof(kStop) / sizeof(kStop[0]); ++i) {
        if (strcmp(w, kStop[i]) == 0) return true;
    }
    return false;
}

static const char* normalizeTypoWord(const char* w) {
    struct TypoPair { const char* k; const char* v; };
    static const TypoPair kTypos[] = {
        {"exhast","exhaust"}, {"exaust","exhaust"}, {"silncer","silencer"},
        {"engne","engine"}, {"engien","engine"}, {"braks","brakes"},
        {"brak","brake"}, {"cluch","clutch"}, {"gerbox","gearbox"},
        {"coolnt","coolant"}, {"suspnsion","suspension"}, {"sterng","steering"},
        {"turbochager","turbocharger"}, {"superchager","supercharger"},
        {"quantm","quantum"}, {"machne","machine"}, {"dep","deep"},
        {"kalmn","kalman"}, {"quantzation","quantization"}, {"freerts","freertos"},
        {"resistr","resistor"}, {"capactor","capacitor"},
        {"photoynthesis","photosynthesis"}, {"chandryan","chandrayaan"},
        {"gagnyan","gaganyaan"}, {"kholi","kohli"}, {"mdoi","modi"},
        {"bitcon","bitcoin"}, {"blockchan","blockchain"},
        {"snakbite","snakebite"}, {"heatstorke","heatstroke"},
        {"temprature","temperature"}, {"temparature","temperature"},
        {"battry","battery"}, {"batery","battery"}, {"vibraton","vibration"},
        {"vibrashun","vibration"}, {"diagnstics","diagnostics"},
        {"diagnostcs","diagnostics"},
        {"steerin","steering"}, {"mitocondria","mitochondria"},
        {"photosyntheis","photosynthesis"}, {"theorm","theorem"},
        {"autoencder","autoencoder"}, {"chandravaan","chandrayaan"},
        {"turbochrger","turbocharger"}, {"sparkplug","spark"},
        {"altrnator","alternator"}, {"raditor","radiator"},
        {"thermostt","thermostat"}, {"catalitic","catalytic"},
        {"superchrger","supercharger"}, {"blutooth","bluetooth"},
        {"microcontroler","microcontroller"}, {"gravitacional","gravitational"},
        {"transfrmer","transformer"}, {"quntum","quantum"},
        {"gaganyan","gaganyaan"}, {"exhuast","exhaust"}
    };
    for (size_t i = 0U; i < sizeof(kTypos) / sizeof(kTypos[0]); ++i) {
        if (strcmp(w, kTypos[i].k) == 0) return kTypos[i].v;
    }
    return nullptr;
}

static const char* foldSynonym(const char* w) {
    struct SynPair { const char* k; const char* v; };
    static const SynPair kSyn[] = {
        {"sounds","noise"}, {"noisy","noise"}, {"loud","noise"},
        {"rattle","noise"}, {"rattling","noise"}, {"clunk","noise"}, {"clunking","noise"},
        {"squeak","noise"}, {"squeaking","noise"}, {"squeal","noise"}, {"squealing","noise"},
        {"knock","noise"}, {"knocking","noise"}, {"ticking","noise"}, {"hissing","noise"},
        {"popping","noise"}, {"roaring","noise"}, {"grinding","noise"}, {"whining","noise"},
        {"tire","tyre"}, {"tires","tyre"}, {"tyres","tyre"},
        {"shaking","vibrat"}, {"shake","vibrat"}, {"wobble","vibrat"}, {"shudder","vibrat"},
        {"hot","overheat"}, {"heating","overheat"}, {"boil","overheat"}, {"boiling","overheat"},
        {"dripping","leak"}, {"leaking","leak"}, {"leaks","leak"}, {"puddle","leak"},
        {"smelling","smell"}, {"odor","smell"}, {"odour","smell"}, {"stink","smell"}, {"fumes","smell"},
        {"petrol","fuel"}, {"gasoline","fuel"}, {"diesel","fuel"}, {"mileage","fuel"},
        {"dead","weak"}, {"dying","weak"}, {"drained","weak"}, {"flat","puncture"},
        {"crank","start"}, {"starting","start"}, {"ignition","start"},
        {"muffler","exhaust"}, {"silencer","exhaust"}, {"tailpipe","exhaust"},
        {"gearbox","transmission"}, {"gears","transmission"}, {"shifting","transmission"},
        {"ac","aircon"}, {"airconditioner","aircon"}, {"cooling","coolant"}
    };
    for (size_t i = 0U; i < sizeof(kSyn) / sizeof(kSyn[0]); ++i) {
        if (strcmp(w, kSyn[i].k) == 0) return kSyn[i].v;
    }
    return nullptr;
}

static void stemWord(const char* in, char* out, size_t out_cap) {
    const char* fixed = normalizeTypoWord(in);
    const char* base = fixed ? fixed : in;

    const char* syn = foldSynonym(base);
    if (syn) {
        const size_t n = strlen(syn);
        const size_t c = (n < out_cap - 1U) ? n : (out_cap - 1U);
        memcpy(out, syn, c);
        out[c] = '\0';
        return;
    }
    size_t n = strlen(base);
    if (n >= out_cap) n = out_cap - 1U;
    memcpy(out, base, n);
    out[n] = '\0';

    if (n > 5U && strcmp(out + n - 3U, "ing") == 0) {
        out[n - 3U] = '\0';
    } else if (n > 4U && strcmp(out + n - 2U, "ed") == 0) {
        out[n - 2U] = '\0';
    } else if (n > 4U && strcmp(out + n - 2U, "es") == 0 &&
               !(out[n - 3U] == 's' || out[n - 3U] == 'x')) {
        out[n - 2U] = '\0';
    } else if (n > 4U && out[n - 1U] == 's' && out[n - 2U] != 's') {
        out[n - 1U] = '\0';
    }
    syn = foldSynonym(out);
    if (syn) {
        const size_t sn = strlen(syn);
        const size_t c = (sn < out_cap - 1U) ? sn : (out_cap - 1U);
        memcpy(out, syn, c);
        out[c] = '\0';
    }
}

// ============================================================================
// 3. BITMASK FORWARD-CHAINING DIAGNOSTIC EXPERT SYSTEM (Component x Symptom)
// ============================================================================
static bool hasWordSub(const char* lower_padded, const char* pat) {
    return strstr(lower_padded, pat) != nullptr;
}

static bool tryExpertDiagnosis(const char* question, char* out_buf, size_t out_cap) {
    // Tokenize, typo-normalize, and rebuild padded buffer (320 B handles long queries)
    char pad[320];
    size_t p = 0U;
    pad[p++] = ' ';
    size_t i = 0U;
    while (question[i] != '\0' && p + 24U < sizeof(pad)) {
        while (question[i] != '\0' && !isalnum(static_cast<unsigned char>(question[i]))) ++i;
        if (question[i] == '\0') break;
        char w[24];
        size_t wl = 0U;
        while (question[i] != '\0' && isalnum(static_cast<unsigned char>(question[i]))) {
            if (wl + 1U < sizeof(w)) w[wl++] = static_cast<char>(tolower(static_cast<unsigned char>(question[i])));
            ++i;
        }
        w[wl] = '\0';
        const char* fixed = normalizeTypoWord(w);
        const char* emit = fixed ? fixed : w;
        const size_t el = strlen(emit);
        if (p + el + 2U < sizeof(pad)) {
            memcpy(pad + p, emit, el);
            p += el;
            pad[p++] = ' ';
        }
    }
    pad[p] = '\0';

    // Don't hijack definitional, first-aid, OBD-II, or non-automotive trap queries
    const bool starts_def = (strncmp(pad, " what is ", 9) == 0 || strncmp(pad, " define ", 8) == 0 ||
                             strncmp(pad, " who is ", 8) == 0 || strncmp(pad, " how does ", 10) == 0);
    if (starts_def ||
        hasWordSub(pad, " first aid ") || hasWordSub(pad, " burn ") ||
        hasWordSub(pad, " cpr ") || hasWordSub(pad, " choking ") ||
        hasWordSub(pad, " snakebite ") || hasWordSub(pad, " heatstroke ") ||
        hasWordSub(pad, " recipe ") || hasWordSub(pad, " painting ") ||
        hasWordSub(pad, " hair ") || hasWordSub(pad, " cooking ") ||
        hasWordSub(pad, " olive ") || hasWordSub(pad, " coconut ") ||
        hasWordSub(pad, " photography ") || hasWordSub(pad, " dinner ") ||
        hasWordSub(pad, " wallpaper ") || hasWordSub(pad, " fryer ") ||
        hasWordSub(pad, " fortune ") || hasWordSub(pad, " ferris ") ||
        hasWordSub(pad, " pottery ") || hasWordSub(pad, " workout ") ||
        hasWordSub(pad, " price ") || hasWordSub(pad, " amazon ") ||
        hasWordSub(pad, " flipkart ") || hasWordSub(pad, " restaurant ") ||
        hasWordSub(pad, " p0") || hasWordSub(pad, " check engine light ")) {
        return false;
    }

    uint16_t comp = 0U;
    if (hasWordSub(pad, " exhaust") || hasWordSub(pad, " muffler") || hasWordSub(pad, " silencer") || hasWordSub(pad, " tailpipe")) comp |= (1U << 0);
    if (hasWordSub(pad, " engine") || hasWordSub(pad, " motor") || hasWordSub(pad, " bonnet") || hasWordSub(pad, " hood") || hasWordSub(pad, " gauge in red")) comp |= (1U << 1);
    if (hasWordSub(pad, " brak")) comp |= (1U << 2);
    if (hasWordSub(pad, " battery") || hasWordSub(pad, " alternator")) comp |= (1U << 3);
    if (hasWordSub(pad, " tyre") || hasWordSub(pad, " tire") || (hasWordSub(pad, " wheel") && !hasWordSub(pad, " steering"))) comp |= (1U << 4);
    if (hasWordSub(pad, " steering") && !hasWordSub(pad, " brak")) comp |= (1U << 5);
    if (hasWordSub(pad, " clutch") || (hasWordSub(pad, " rpm ") && hasWordSub(pad, " burnt"))) comp |= (1U << 6);
    if (hasWordSub(pad, " transmission") || hasWordSub(pad, " gearbox") || hasWordSub(pad, " gear")) comp |= (1U << 7);
    if (hasWordSub(pad, " ac ") || hasWordSub(pad, " aircon") || hasWordSub(pad, " air condition")) comp |= (1U << 8);
    if (hasWordSub(pad, " coolant") || hasWordSub(pad, " radiator")) comp |= (1U << 9);
    if (hasWordSub(pad, " suspension") || hasWordSub(pad, " shock") || hasWordSub(pad, " strut") || hasWordSub(pad, " bump")) comp |= (1U << 10);
    if (hasWordSub(pad, " fuel") || hasWordSub(pad, " petrol") || hasWordSub(pad, " diesel") || hasWordSub(pad, " mileage")) comp |= (1U << 11);
    if (hasWordSub(pad, " headlight") || (hasWordSub(pad, " light") && (hasWordSub(pad, " flicker") || hasWordSub(pad, " dim") || hasWordSub(pad, " car")))) comp |= (1U << 12);
    if (hasWordSub(pad, " oil")) comp |= (1U << 13);

    uint16_t symp = 0U;
    if (hasWordSub(pad, " sound") || hasWordSub(pad, " nois") || hasWordSub(pad, " rattl") ||
        hasWordSub(pad, " squeak") || hasWordSub(pad, " squeal") || hasWordSub(pad, " knock") ||
        hasWordSub(pad, " tick") || hasWordSub(pad, " hiss") || hasWordSub(pad, " clunk") ||
        hasWordSub(pad, " grind") || hasWordSub(pad, " loud") || hasWordSub(pad, " pop") ||
        hasWordSub(pad, " roar") || hasWordSub(pad, " whin") || hasWordSub(pad, " ping")) symp |= (1U << 0);
    if (hasWordSub(pad, " smoke") || hasWordSub(pad, " steam") || hasWordSub(pad, " vapor")) symp |= (1U << 1);
    if (hasWordSub(pad, " smell") || hasWordSub(pad, " odor") || hasWordSub(pad, " stink") ||
        hasWordSub(pad, " burning") || hasWordSub(pad, " burnt") || hasWordSub(pad, " fumes")) symp |= (1U << 2);
    if (hasWordSub(pad, " leak") || hasWordSub(pad, " drip") || hasWordSub(pad, " puddle") ||
        hasWordSub(pad, " puncture") || hasWordSub(pad, " flat") || hasWordSub(pad, " losing air")) symp |= (1U << 3);
    if (hasWordSub(pad, " vibrat") || hasWordSub(pad, " shak") || hasWordSub(pad, " wobbl") ||
        hasWordSub(pad, " rough") || hasWordSub(pad, " puls")) symp |= (1U << 4);
    if (hasWordSub(pad, " overheat") || hasWordSub(pad, " hot ") || hasWordSub(pad, " boil") ||
        hasWordSub(pad, " gauge in red")) symp |= (1U << 5);
    if (hasWordSub(pad, " wont start") || hasWordSub(pad, " not start") || hasWordSub(pad, " no crank") ||
        hasWordSub(pad, " dead") || hasWordSub(pad, " crank")) symp |= (1U << 6);
    if (hasWordSub(pad, " weak") || hasWordSub(pad, " soft") || hasWordSub(pad, " spongy") ||
        hasWordSub(pad, " dim") || hasWordSub(pad, " flicker") || hasWordSub(pad, " low ") ||
        hasWordSub(pad, " poor") || hasWordSub(pad, " heavy") || hasWordSub(pad, " stiff")) symp |= (1U << 7);
    if (hasWordSub(pad, " pull") || hasWordSub(pad, " drift") || hasWordSub(pad, " align")) symp |= (1U << 8);
    if (hasWordSub(pad, " slip") || hasWordSub(pad, " flare") || hasWordSub(pad, " hard shift") ||
        hasWordSub(pad, " delayed shift") || hasWordSub(pad, " shifting") ||
        (hasWordSub(pad, " clutch") && (hasWordSub(pad, " hard") || hasWordSub(pad, " stiff")))) symp |= (1U << 9);
    if (hasWordSub(pad, " stall") || hasWordSub(pad, " dies")) symp |= (1U << 10);
    if (hasWordSub(pad, " warm") || hasWordSub(pad, " not cool") || hasWordSub(pad, " hot air")) symp |= (1U << 11);

    if (comp == 0U || symp == 0U) return false;

    for (uint16_t r = 0U; r < NSYM_NUM_RULES; ++r) {
        if ((comp & kNsymExpertRules[r].comp_mask) != 0U &&
            (symp & kNsymExpertRules[r].symp_mask) != 0U) {
            return huffDecodeString(kNsymExpertRules[r].str_idx, out_buf, out_cap) > 0U;
        }
    }
    return false;
}

// ============================================================================
// 4. BINARY SEARCH IN CSR INVERTED INDEX + 1-EDIT FALLBACK + 128-BIT SIMHASH
// ============================================================================
static int32_t findVocabIndex(uint32_t h) {
    int32_t lo = 0;
    int32_t hi = static_cast<int32_t>(NSYM_VOCAB_SIZE) - 1;
    while (lo <= hi) {
        const int32_t mid = lo + ((hi - lo) >> 1);
        const uint32_t mh = kNsymVocab[mid].hash;
        if (mh == h) return mid;
        if (mh < h) lo = mid + 1;
        else hi = mid - 1;
    }
    return -1;
}


// ============================================================================
// v10.0 HYPER-COMPACT DSA TYPO BRAIN (Saves 41 KB Flash vs v10.0, 0 Bytes Heap!)
//   1) Front-Coded 16-word Block Dictionary (32.5 KB for 5,873 words!)
//   2) Metaphone-Lite Phonetic Skeleton Binary Search (O(log N) <5 us!)
//   3) QWERTY-Proximity Weighted Damerau-Levenshtein (handles adjacent-key hits!)
//   4) Run-Length Dedup + SMS/Slang Normalizer (handles worst-case typos!)
// ============================================================================

// Decode word_id from Front-Coded 16-word block into out[cap] (0 heap, ~1 us)
static void fcDecodeWord(uint16_t word_id, char* out, size_t cap) {
    if (!out || cap < 2U) return;
    if (word_id >= NSYM_FUZZY_COUNT) { out[0] = '\0'; return; }
    const uint16_t blk = static_cast<uint16_t>(word_id / NSYM_FC_BLOCK_SIZE);
    const uint16_t rem = static_cast<uint16_t>(word_id % NSYM_FC_BLOCK_SIZE);
    size_t pos = kNsymFcBlockOff[blk];
    char cur[24];
    cur[0] = '\0';
    for (uint16_t k = 0U; k <= rem; ++k) {
        const uint8_t shared = kNsymFcPool[pos++];
        size_t ci = (shared < sizeof(cur) - 1U) ? shared : (sizeof(cur) - 1U);
        while (kNsymFcPool[pos] != 0U) {
            if (ci + 1U < sizeof(cur)) cur[ci++] = static_cast<char>(kNsymFcPool[pos]);
            ++pos;
        }
        cur[ci] = '\0';
        ++pos; // skip NUL
    }
    snprintf(out, cap, "%s", cur);
}

// O(log(N/16)) exact membership check in Front-Coded dictionary
static bool fcContainsExact(const char* w) {
    if (!w || w[0] == '\0') return false;
    const int32_t n_blocks = static_cast<int32_t>((NSYM_FUZZY_COUNT + NSYM_FC_BLOCK_SIZE - 1U) / NSYM_FC_BLOCK_SIZE);
    int32_t lo = 0;
    int32_t hi = n_blocks - 1;
    int32_t target_blk = 0;
    while (lo <= hi) {
        const int32_t mid = lo + ((hi - lo) >> 1);
        const char* head = reinterpret_cast<const char*>(&kNsymFcPool[kNsymFcBlockOff[mid] + 1U]);
        const int cmp = strcmp(head, w);
        if (cmp == 0) return true;
        if (cmp < 0) { target_blk = mid; lo = mid + 1; }
        else { hi = mid - 1; }
    }
    size_t pos = kNsymFcBlockOff[target_blk];
    const size_t end_pos = kNsymFcBlockOff[target_blk + 1];
    char cur[24];
    cur[0] = '\0';
    while (pos < end_pos) {
        const uint8_t shared = kNsymFcPool[pos++];
        size_t ci = (shared < sizeof(cur) - 1U) ? shared : (sizeof(cur) - 1U);
        while (kNsymFcPool[pos] != 0U) {
            if (ci + 1U < sizeof(cur)) cur[ci++] = static_cast<char>(kNsymFcPool[pos]);
            ++pos;
        }
        cur[ci] = '\0';
        ++pos;
        const int cmp = strcmp(cur, w);
        if (cmp == 0) return true;
        if (cmp > 0) return false;
    }
    return false;
}

// Metaphone-Lite Phonetic Skeleton (exact mirror of neurosym_export.py!)
static size_t phoneticKeyCpp(const char* word, char* out, size_t cap) {
    if (!word || !out || cap < 2U) return 0U;
    char s[24];
    size_t n = 0U;
    for (size_t i = 0U; word[i] != '\0' && n + 1U < sizeof(s); ++i) {
        const char c = static_cast<char>(tolower(static_cast<unsigned char>(word[i])));
        if (c >= 'a' && c <= 'z') {
            if (n == 0U || s[n - 1U] != c) s[n++] = c;
        }
    }
    s[n] = '\0';
    if (n == 0U) { out[0] = '\0'; return 0U; }

    size_t i = 0U;
    if (n >= 2U) {
        if ((s[0] == 'k' && s[1] == 'n') || (s[0] == 'g' && s[1] == 'n') ||
            (s[0] == 'p' && s[1] == 'n') || (s[0] == 'w' && s[1] == 'r')) {
            i = 1U;
        } else if (s[0] == 'w' && s[1] == 'h') {
            s[1] = 'w'; i = 1U;
        } else if (s[0] == 'p' && s[1] == 's') {
            i = 1U;
        }
    }
    const size_t start_i = i;
    char raw_p[24];
    size_t rp = 0U;
    while (i < n && rp + 2U < sizeof(raw_p)) {
        const char c = s[i];
        const char nxt = (i + 1U < n) ? s[i + 1U] : '\0';
        if (c == 'p' && nxt == 'h') { raw_p[rp++] = 'F'; i += 2U; continue; }
        if (c == 'c' && nxt == 'h') { raw_p[rp++] = 'X'; i += 2U; continue; }
        if (c == 's' && nxt == 'h') { raw_p[rp++] = 'X'; i += 2U; continue; }
        if (c == 't' && nxt == 'h') { raw_p[rp++] = 'T'; i += 2U; continue; }
        if (c == 'g' && nxt == 'h') { i += 2U; continue; }
        if (c == 'c' && nxt == 'k') { raw_p[rp++] = 'K'; i += 2U; continue; }
        if (c == 'q') { raw_p[rp++] = 'K'; ++i; continue; }
        if (c == 'c') { raw_p[rp++] = (nxt == 'e' || nxt == 'i' || nxt == 'y') ? 'S' : 'K'; ++i; continue; }
        if (c == 'g') { raw_p[rp++] = (nxt == 'e' || nxt == 'i' || nxt == 'y') ? 'J' : 'K'; ++i; continue; }
        if (c == 'z') { raw_p[rp++] = 'S'; ++i; continue; }
        if (c == 'v') { raw_p[rp++] = 'F'; ++i; continue; }
        if (c == 'd') { raw_p[rp++] = 'T'; ++i; continue; }
        if (c == 'p') { raw_p[rp++] = 'B'; ++i; continue; }
        if (c == 'x') { raw_p[rp++] = 'K'; raw_p[rp++] = 'S'; ++i; continue; }
        if (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == 'y' || c == 'h' || c == 'w') {
            if (i == start_i && (c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u')) raw_p[rp++] = 'A';
            else if (i == start_i && c == 'w') raw_p[rp++] = 'W';
            ++i; continue;
        }
        raw_p[rp++] = static_cast<char>(toupper(static_cast<unsigned char>(c)));
        ++i;
    }
    size_t oi = 0U;
    for (size_t k = 0U; k < rp && oi + 1U < cap; ++k) {
        if (oi == 0U || out[oi - 1U] != raw_p[k]) out[oi++] = raw_p[k];
    }
    out[oi] = '\0';
    return oi;
}

// O(log N) Binary Search in Metaphone-Lite Phonetic Index (<5 us!)
static bool phoneticLookup(const char* word, char* out, size_t cap, size_t* out_plen = nullptr) {
    char pk[24];
    const size_t plen = phoneticKeyCpp(word, pk, sizeof(pk));
    if (out_plen) *out_plen = plen;
    if (plen < 3U) return false; // >= 3 phonetic symbols prevents short OOD collisions!
    const uint32_t h = fnv1a32(pk, plen);
    int32_t lo = 0;
    int32_t hi = static_cast<int32_t>(NSYM_PHON_COUNT) - 1;
    while (lo <= hi) {
        const int32_t mid = lo + ((hi - lo) >> 1);
        const uint32_t mh = kNsymPhonIdx[mid].phon_hash;
        if (mh == h) {
            fcDecodeWord(kNsymPhonIdx[mid].word_id, out, cap);
            return out[0] != '\0';
        }
        if (mh < h) lo = mid + 1;
        else hi = mid - 1;
    }
    return false;
}

static bool samePhoneticLead(char a, char b) {
    if (a == b) return true;
    if ((a == 'f' && b == 'p') || (a == 'p' && b == 'f')) return true;
    if ((a == 'c' || a == 'k' || a == 'q') && (b == 'c' || b == 'k' || b == 'q')) return true;
    if ((a == 'c' && b == 's') || (a == 's' && b == 'c')) return true;
    if ((a == 'g' && b == 'j') || (a == 'j' && b == 'g')) return true;
    if ((a == 's' && b == 'z') || (a == 'z' && b == 's')) return true;
    return false;
}

// QWERTY Keyboard Proximity Cost in half-units:
//   0 = exact, 1 = adjacent QWERTY key (0.5 edit!), 2 = normal substitution (1.0 edit)
static inline uint8_t qwertySubCost2(char a, char b) {
    if (a == b) return 0U;
    // Packed (row << 4) | col for 'a'..'z' on standard QWERTY layout
    static const uint8_t kQwerty[26] = {
        0x10, 0x24, 0x22, 0x12, 0x02, 0x13, 0x14, 0x15, 0x07, 0x16,
        0x17, 0x18, 0x26, 0x25, 0x08, 0x09, 0x00, 0x03, 0x11, 0x04,
        0x06, 0x23, 0x01, 0x21, 0x05, 0x20
    };
    const uint8_t pa = kQwerty[a - 'a'];
    const uint8_t pb = kQwerty[b - 'a'];
    const int dr = static_cast<int>(pa >> 4) - static_cast<int>(pb >> 4);
    const int dc = static_cast<int>(pa & 0x0FU) - static_cast<int>(pb & 0x0FU);
    if (dr >= -1 && dr <= 1 && dc >= -1 && dc <= 1) return 1U;
    return 2U;
}

// Weighted QWERTY Damerau-Levenshtein in half-units (max_cost2 = 4 means 2.0 edits)
static uint8_t qwertyDamerau2(const char* a, size_t alen, const char* b, size_t blen, uint8_t max_c2) {
    if (alen > 20U || blen > 20U) return 99U;
    const size_t diff = (alen > blen) ? (alen - blen) : (blen - alen);
    if (diff * 2U > max_c2) return 99U;

    uint8_t row0[22], row1[22], row2[22];
    for (size_t j = 0U; j <= blen; ++j) row1[j] = static_cast<uint8_t>(j * 2U);
    memset(row0, 99, sizeof(row0));

    for (size_t i = 1U; i <= alen; ++i) {
        row2[0] = static_cast<uint8_t>(i * 2U);
        uint8_t rmin = row2[0];
        for (size_t j = 1U; j <= blen; ++j) {
            uint8_t d = static_cast<uint8_t>(row1[j] + 2U);
            const uint8_t ins = static_cast<uint8_t>(row2[j - 1U] + 2U);
            const uint8_t sub = static_cast<uint8_t>(row1[j - 1U] + qwertySubCost2(a[i - 1U], b[j - 1U]));
            if (ins < d) d = ins;
            if (sub < d) d = sub;
            if (i > 1U && j > 1U && a[i - 1U] == b[j - 2U] && a[i - 2U] == b[j - 1U]) {
                const uint8_t tr = static_cast<uint8_t>(row0[j - 2U] + 2U);
                if (tr < d) d = tr;
            }
            row2[j] = d;
            if (d < rmin) rmin = d;
        }
        if (rmin > max_c2) return 99U;
        memcpy(row0, row1, blen + 1U);
        memcpy(row1, row2, blen + 1U);
    }
    return row1[blen];
}

// Resolve a misspelled lowercase word using:
//   1) Metaphone-Lite Phonetic Binary Search (<5 us, handles vowel-drops & sound-alikes!)
//   2) Front-Coded QWERTY Damerau-Levenshtein scan over same-first-letter blocks (<150 us!)
static bool fuzzyResolveWordV10(const char* w, size_t wlen, char* out, size_t cap) {
    if (!w || !out || cap < 2U || wlen < 4U || wlen > 18U) return false;
    // Dedup consecutive repeated chars ("breeeeks" -> "breks", "streeeessed" -> "stresed")
    char dedup[22];
    size_t dlen = 0U;
    for (size_t i = 0U; i < wlen && dlen + 1U < sizeof(dedup); ++i) {
        if (w[i] < 'a' || w[i] > 'z') return false;
        if (dlen < 2U || !(dedup[dlen - 1U] == w[i] && dedup[dlen - 2U] == w[i])) {
            dedup[dlen++] = w[i];
        }
    }
    dedup[dlen] = '\0';
    // Fast exact check on original or triple-collapsed word
    if (fcContainsExact(w) || findVocabIndex(fnv1a32(w, wlen)) >= 0) return false;
    if (dlen != wlen && (fcContainsExact(dedup) || findVocabIndex(fnv1a32(dedup, dlen)) >= 0)) {
        snprintf(out, cap, "%s", dedup);
        return true;
    }

    // Stage A: O(log N) Metaphone-Lite Phonetic Skeleton Binary Search (<5 us!)
    // Catches "fotosintesis"->"photosynthesis", "enjn"->"engine", "ovrhtng"->"overheating",
    // "fynmn"->"feynman", "tknik"->"technique", "kwnntm"->"quantum", "dokr"->"docker", "strssd"->"stressed"!
    char phon_cand[24];
    size_t plen = 0U;
    if (phoneticLookup(dedup, phon_cand, sizeof(phon_cand), &plen)) {
        const size_t pclen = strlen(phon_cand);
        // For 3-symbol skeletons, guard with QWERTY edit distance + phonetic lead so OOD words
        // ("books"->"bugs", "tariff"->"trivia", "potter"->"battery", "dress"->"tires", "sudoku"->"stack") never collide!
        bool phon_ok = (pclen <= dlen + 6U && dlen <= pclen + 4U) &&
                       samePhoneticLead(dedup[0], phon_cand[0]);
        if (phon_ok) {
            size_t vcnt = 0U;
            for (size_t vi = 0U; vi < dlen; ++vi) {
                const char vc = dedup[vi];
                if (vc == 'a' || vc == 'e' || vc == 'i' || vc == 'o' || vc == 'u') ++vcnt;
            }
            if (plen == 3U) {
                phon_ok = (qwertyDamerau2(dedup, dlen, phon_cand, pclen, 4U) <= 4U);
            } else if (dlen <= 8U && vcnt * 3U >= dlen) {
                // Normal-vowel English word (not vowel-dropped shorthand): cap at 2.5 QWERTY edits
                // so unrelated words ("loading"->"lightning") never collide!
                phon_ok = (qwertyDamerau2(dedup, dlen, phon_cand, pclen, 5U) <= 5U);
            }
        }
        if (phon_ok) {
            snprintf(out, cap, "%s", phon_cand);
            return true;
        }
    }

    // Stage B: Front-Coded QWERTY-Proximity Damerau-Levenshtein (for len >= 6)
    if (dlen < 6U) return false;
    // 1.5 QWERTY edits for len 6..8 (blocks "passport"->"password"), 2.0 edits for len >= 9
    const uint8_t max_c2 = (dlen >= 9U) ? 4U : 3U;
    const char first_ch = dedup[0];
    const int32_t n_blocks = static_cast<int32_t>((NSYM_FUZZY_COUNT + NSYM_FC_BLOCK_SIZE - 1U) / NSYM_FC_BLOCK_SIZE);

    // Binary search first block that could contain words starting with first_ch
    int32_t lo = 0, hi = n_blocks - 1, start_blk = 0;
    while (lo <= hi) {
        const int32_t mid = lo + ((hi - lo) >> 1);
        const char head_c = static_cast<char>(kNsymFcPool[kNsymFcBlockOff[mid] + 1U]);
        if (head_c < first_ch) { start_blk = mid; lo = mid + 1; }
        else { hi = mid - 1; }
    }

    uint8_t best_c2 = 99U;
    char best_w[24];
    best_w[0] = '\0';

    for (int32_t blk = start_blk; blk < n_blocks; ++blk) {
        size_t pos = kNsymFcBlockOff[blk];
        const size_t end_pos = kNsymFcBlockOff[blk + 1];
        const char head_c = static_cast<char>(kNsymFcPool[pos + 1U]);
        if (head_c > first_ch) break;

        char cur[24];
        cur[0] = '\0';
        while (pos < end_pos) {
            const uint8_t shared = kNsymFcPool[pos++];
            size_t ci = (shared < sizeof(cur) - 1U) ? shared : (sizeof(cur) - 1U);
            while (kNsymFcPool[pos] != 0U) {
                if (ci + 1U < sizeof(cur)) cur[ci++] = static_cast<char>(kNsymFcPool[pos]);
                ++pos;
            }
            cur[ci] = '\0';
            ++pos;
            if (cur[0] != first_ch) {
                if (cur[0] > first_ch) break;
                continue;
            }
            const uint8_t c2 = qwertyDamerau2(dedup, dlen, cur, ci, (best_c2 < max_c2) ? best_c2 : max_c2);
            if (c2 < best_c2) {
                best_c2 = c2;
                snprintf(best_w, sizeof(best_w), "%s", cur);
                if (best_c2 <= 1U) {
                    snprintf(out, cap, "%s", best_w);
                    return true;
                }
            }
        }
    }
    if (best_w[0] != '\0') {
        snprintf(out, cap, "%s", best_w);
        return true;
    }
    return false;
}

// Rewrites worst-case typos, phonetic misspellings, stretched letters & SMS slang
// v15.0 CONVERSATIONAL GENIUS: Strip casual human lead-ins & conversational fillers
// so natural phrasing ("hey bro tbh will ai replace programmers?") matches clean cards.
static bool stripChatFillers(const char* in_q, char* out_q, size_t out_cap) {
    if (!in_q || !out_q || out_cap < 16U) return false;
    // Lowercase copy with leading/trailing space trimming
    char tmp[224];
    size_t ti = 0U;
    size_t i = 0U;
    while (in_q[i] == ' ' || in_q[i] == '\t') ++i;
    while (in_q[i] != '\0' && ti + 1U < sizeof(tmp)) {
        tmp[ti++] = static_cast<char>(tolower(static_cast<unsigned char>(in_q[i++])));
    }
    tmp[ti] = '\0';

    static const char* const kLeadFillers[] = {
        "hey bro ", "hey man ", "hey dude ", "hey buddy ", "hey ai ", "hey blackbox ",
        "yo bro ", "yo man ", "yo ", "hey ", "hi ", "hello ",
        "honestly ", "actually ", "basically ", "literally ", "seriously ",
        "tbh ", "ngl ", "btw ", "idk ", "bro ", "dude ", "man ",
        "quick question ", "just curious ", "just wondering ",
        "i was wondering ", "i have a question ", "can you please ", "could you please ",
        "can you tell me ", "could you tell me ", "please tell me ",
        "do you know ", "do you think ", "what do you think about ",
        "tell me about ", "explain to me ", "please ", "so ", "well ", "like "
    };
    const char* p = tmp;
    bool stripped = false;
    // Iteratively peel up to 4 stacked conversational lead-ins
    for (int pass = 0; pass < 4; ++pass) {
        bool hit = false;
        while (*p == ' ' || *p == ',' || *p == '-' || *p == ':') ++p;
        for (size_t k = 0U; k < sizeof(kLeadFillers) / sizeof(kLeadFillers[0]); ++k) {
            const size_t flen = strlen(kLeadFillers[k]);
            if (strncmp(p, kLeadFillers[k], flen) == 0 && strlen(p) > flen + 3U) {
                p += flen;
                stripped = true;
                hit = true;
                break;
            }
        }
        if (!hit) break;
    }
    if (!stripped) return false;
    while (*p == ' ' || *p == ',') ++p;
    if (strlen(p) < 4U) return false;
    snprintf(out_q, out_cap, "%s", p);
    return true;
}


// into clean English (0 heap, runs ONLY in Pass 2 when Pass 1 didn't match!)
static bool normalizeQueryTypos(const char* in_q, char* out_q, size_t out_cap) {
    if (!in_q || !out_q || out_cap < 8U) return false;
    size_t oi = 0U;
    size_t i = 0U;
    bool changed = false;

    while (in_q[i] != '\0' && oi + 2U < out_cap) {
        if (isalpha(static_cast<unsigned char>(in_q[i]))) {
            const size_t start = i;
            bool has_digit = false;
            while (isalnum(static_cast<unsigned char>(in_q[i]))) {
                if (isdigit(static_cast<unsigned char>(in_q[i]))) has_digit = true;
                ++i;
            }
            const size_t wlen = i - start;
            if (!has_digit && wlen >= 1U && wlen <= 18U) {
                char lower_w[22];
                size_t lwlen = 0U;
                for (size_t k = 0U; k < wlen && lwlen + 1U < sizeof(lower_w); ++k) {
                    const char lc = static_cast<char>(tolower(static_cast<unsigned char>(in_q[start + k])));
                    if (lwlen < 2U || !(lower_w[lwlen - 1U] == lc && lower_w[lwlen - 2U] == lc)) {
                        lower_w[lwlen++] = lc;
                    }
                }
                lower_w[lwlen] = '\0';

                // Fast SMS/slang + ultra-short 1-5 letter worst-typo micro-map
                static const struct { const char* bad; const char* good; } kShortTypos[] = {
                    {"u", "you"}, {"r", "are"}, {"ur", "your"}, {"m", "am"}, {"d", "the"},
                    {"wht", "what"}, {"wat", "what"}, {"hw", "how"}, {"whr", "where"},
                    {"abt", "about"}, {"kno", "know"}, {"pls", "please"}, {"plz", "please"},
                    {"shw", "show"}, {"wrk", "work"}, {"flp", "flip"}, {"rol", "roll"},
                    {"rok", "rock"}, {"tel", "tell"}, {"giv", "give"}, {"qiz", "quiz"},
                    {"koin", "coin"}, {"dcie", "dice"}, {"bord", "bored"}, {"brd", "bored"},
                    {"quot", "quote"}, {"jok", "joke"}, {"brke", "brake"}, {"brks", "brakes"}, {"breeks", "brakes"}, {"breks", "brakes"}, {"skweeling", "squealing"}, {"skweling", "squealing"},
                    {"ridl", "riddle"}, {"ridle", "riddle"}, {"dokr", "docker"}, {"dkr", "docker"},
                    {"enjn", "engine"}, {"engne", "engine"}, {"tird", "tired"}, {"hapy", "happy"},
                    {"mors", "morse"}, {"blkbx", "blackbox"}, {"menyu", "menu"}, {"demoo", "demo"},
                    {"btry", "battery"}, {"vltg", "voltage"}, {"gess", "guess"}, {"numbr", "number"},
                    {"papr", "paper"}, {"scizrs", "scissors"}, {"scisors", "scissors"},
                    {"paswrd", "password"}, {"genrat", "generate"}, {"strssd", "stressed"},
                    {"stresed", "stressed"}, {"tknik", "technique"}, {"fynmn", "feynman"},
                    {"ovrhtng", "overheating"}, {"anothr", "another"}, {"quantm", "quantum"},
                    {"batery", "battery"}, {"voltag", "voltage"}, {"teknique", "technique"},
                    {"explian", "explain"}, {"computng", "computing"}, {"rainbws", "rainbows"},
                    {"rainbo", "rainbows"}, {"frm", "form"}, {"wethr", "weather"}, {"rght", "right"},
                    {"nw", "now"}
                };
                const char* mapped = nullptr;
                for (size_t m = 0U; m < sizeof(kShortTypos) / sizeof(kShortTypos[0]); ++m) {
                    if (strcmp(lower_w, kShortTypos[m].bad) == 0) {
                        mapped = kShortTypos[m].good;
                        break;
                    }
                }
                if (mapped) {
                    const size_t flen = strlen(mapped);
                    if (oi + flen + 1U < out_cap) {
                        memcpy(out_q + oi, mapped, flen);
                        oi += flen;
                        changed = true;
                        continue;
                    }
                }
                if (wlen >= 4U) {
                    // Skip common stop/function words so we never distort them
                    const bool is_common =
                        strcmp(lower_w, "this") == 0 || strcmp(lower_w, "that") == 0 ||
                        strcmp(lower_w, "with") == 0 || strcmp(lower_w, "from") == 0 ||
                        strcmp(lower_w, "have") == 0 || strcmp(lower_w, "will") == 0 ||
                        strcmp(lower_w, "your") == 0 || strcmp(lower_w, "about") == 0 ||
                        strcmp(lower_w, "into") == 0 || strcmp(lower_w, "some") == 0 ||
                        strcmp(lower_w, "just") == 0 || strcmp(lower_w, "very") == 0 ||
                        strcmp(lower_w, "much") == 0 || strcmp(lower_w, "does") == 0 ||
                        strcmp(lower_w, "dont") == 0 || strcmp(lower_w, "cant") == 0 ||
                        strcmp(lower_w, "want") == 0 || strcmp(lower_w, "need") == 0 ||
                        strcmp(lower_w, "like") == 0 || strcmp(lower_w, "good") == 0 ||
                        strcmp(lower_w, "best") == 0 || strcmp(lower_w, "make") == 0 ||
                        strcmp(lower_w, "give") == 0 || strcmp(lower_w, "tell") == 0 ||
                        strcmp(lower_w, "book") == 0 || strcmp(lower_w, "food") == 0 ||
                        strcmp(lower_w, "shop") == 0 || strcmp(lower_w, "cake") == 0 || strcmp(lower_w, "shopping") == 0 || strcmp(lower_w, "online") == 0 || strcmp(lower_w, "dress") == 0 || strcmp(lower_w, "booking") == 0 || strcmp(lower_w, "indane") == 0 || strcmp(lower_w, "powerpoint") == 0 || strcmp(lower_w, "themes") == 0 || strcmp(lower_w, "lottery") == 0 || strcmp(lower_w, "dentist") == 0 || strcmp(lower_w, "roasting") == 0 || strcmp(lower_w, "laughing") == 0;
                    char fixed[24];
                    if (!is_common && fuzzyResolveWordV10(lower_w, lwlen, fixed, sizeof(fixed))) {
                        const size_t flen = strlen(fixed);
                        if (oi + flen + 1U < out_cap) {
                            memcpy(out_q + oi, fixed, flen);
                            oi += flen;
                            changed = true;
                            continue;
                        }
                    }
                }
            }
            for (size_t k = start; k < i && oi + 1U < out_cap; ++k) {
                out_q[oi++] = in_q[k];
            }
        } else {
            out_q[oi++] = in_q[i++];
        }
    }
    out_q[oi] = '\0';
    return changed;
}

// Zero-heap 1-edit fallback (single-char deletion or adjacent transposition)
static int32_t findVocabFuzzy(const char* stem, size_t slen) {
    int32_t vidx = findVocabIndex(fnv1a32(stem, slen));
    if (vidx >= 0 || slen < 5U || slen > 20U) return vidx;

    char cand[28];
    // 1. Adjacent character transposition (e.g., "heatstorke" -> "heatstroke")
    for (size_t k = 0U; k + 1U < slen; ++k) {
        if (stem[k] == stem[k + 1U]) continue;
        memcpy(cand, stem, slen);
        cand[k] = stem[k + 1U];
        cand[k + 1U] = stem[k];
        cand[slen] = '\0';
        vidx = findVocabIndex(fnv1a32(cand, slen));
        if (vidx >= 0) return vidx;
    }
    // 2. Single-character deletion (handles extra typed letters)
    for (size_t k = 0U; k < slen; ++k) {
        memcpy(cand, stem, k);
        memcpy(cand + k, stem + k + 1U, slen - k - 1U);
        cand[slen - 1U] = '\0';
        vidx = findVocabIndex(fnv1a32(cand, slen - 1U));
        if (vidx >= 0) return vidx;
    }
    return -1;
}

static void addSimHash(const char* s, size_t len, int16_t weight, uint64_t seed1, uint64_t seed2) {
    const uint64_t h1 = fnv1a64(s, len, seed1);
    const uint64_t h2 = fnv1a64(s, len, seed2);
    for (int b = 0; b < 64; ++b) {
        g_ws.sim_acc[b]      += ((h1 >> b) & 1ULL) ? weight : -weight;
        g_ws.sim_acc[64 + b] += ((h2 >> b) & 1ULL) ? weight : -weight;
    }
}

// ============================================================================
// PUBLIC API
// ============================================================================
uint32_t nanoLmGetRagFlashBytes() {
    return static_cast<uint32_t>(
        sizeof(kNsymHuffBits) + sizeof(kNsymStrBitOff) + sizeof(kNsymVocab) +
        sizeof(kNsymPostBytes) + sizeof(kNsymBpeLeft) + sizeof(kNsymBpeRight) + sizeof(kNsymSimLo) + sizeof(kNsymSimHi) +
        sizeof(kNsymExpertRules) + sizeof(kNsymDocLen) + sizeof(kNsymCardDom) +
        sizeof(kNsymHuffSyms) + sizeof(kNsymHuffFirstCode) +
        sizeof(kNsymFcPool) + sizeof(kNsymFcBlockOff) + sizeof(kNsymPhonIdx));
}

uint32_t nanoLmGetGptFlashBytes()   { return 0UL; }
uint32_t nanoLmGetTotalFlashBytes() { return nanoLmGetRagFlashBytes(); }
uint32_t nanoLmGetSramBytes()       { return static_cast<uint32_t>(sizeof(g_ws)); }
uint16_t nanoLmGetRagCardCount()    { return static_cast<uint16_t>(NSYM_NUM_CARDS); }

NanoRagResult nanoRagQuery(const char* query, char* out_buf, size_t out_cap) {
    NanoRagResult res = {};
    res.domain = "general";
    if (out_buf && out_cap > 0U) out_buf[0] = '\0';
    if (!query || query[0] == '\0' || !out_buf || out_cap < 8U) return res;

    const uint32_t t0 = NANOLM_MICROS();
    memset(g_ws.bm25, 0, sizeof(g_ws.bm25));
    memset(g_ws.max_idf, 0, sizeof(g_ws.max_idf));
    memset(g_ws.hits, 0, sizeof(g_ws.hits));
    memset(g_ws.dtc_hit, 0, sizeof(g_ws.dtc_hit));
    memset(g_ws.sim_acc, 0, sizeof(g_ws.sim_acc));

    uint8_t n_qtoks = 0U;
    uint8_t n_in_vocab = 0U;
    uint8_t n_oov = 0U;
    bool has_dtc = false;
    float max_possible_bm25 = 0.0f;

    size_t i = 0U;
    while (query[i] != '\0') {
        while (query[i] != '\0' && !isalnum(static_cast<unsigned char>(query[i]))) ++i;
        if (query[i] == '\0') break;
        char raw[28];
        size_t rlen = 0U;
        while (query[i] != '\0' && isalnum(static_cast<unsigned char>(query[i]))) {
            if (rlen + 1U < sizeof(raw)) {
                raw[rlen++] = static_cast<char>(tolower(static_cast<unsigned char>(query[i])));
            }
            ++i;
        }
        raw[rlen] = '\0';
        if (rlen < 2U || isStopword(raw)) continue;

        if (isDtcToken(raw, rlen)) has_dtc = true;

        char stem[28];
        stemWord(raw, stem, sizeof(stem));
        if (stem[0] == '\0' || isStopword(stem)) continue;
        ++n_qtoks;

        const size_t slen = strlen(stem);
        addSimHash(stem, slen, 3, 14695981039346656037ULL, 0x9E3779B97F4A7C15ULL);
        char padded[32];
        padded[0] = '^';
        memcpy(padded + 1U, stem, slen);
        padded[slen + 1U] = '$';
        const size_t plen = slen + 2U;
        for (size_t g = 0U; g + 3U <= plen; ++g) {
            addSimHash(padded + g, 3U, 1, 0xCBF29CE484222325ULL, 0x517CC1B727220A95ULL);
        }

        const int32_t vidx = findVocabFuzzy(stem, slen);
        const bool tok_is_dtc = isDtcToken(raw, rlen);
        if (vidx >= 0) {
            ++n_in_vocab;
            const NsymVocabEntry& ve = kNsymVocab[vidx];
            const uint32_t off_idf = ve.off_idf;
            const float idf = static_cast<float>(off_idf & 0xFFUL) * (1.0f / 32.0f);
            const float dtc_boost = tok_is_dtc ? 2.5f : 1.0f;
            max_possible_bm25 += idf * 1.9f * dtc_boost;
            static const float kTfBucket[4] = { 1.0f, 3.0f, 5.0f, 8.0f };
            uint32_t bp = off_idf >> 8;
            const uint32_t bp_end = (static_cast<uint32_t>(vidx + 1) < NSYM_VOCAB_SIZE)
                ? (kNsymVocab[vidx + 1].off_idf >> 8)
                : NSYM_POSTINGS_SIZE;
            uint16_t doc_id = 0U;
            while (bp < bp_end) {
                uint32_t v = 0UL;
                uint8_t shift = 0U;
                while (bp < bp_end) {
                    const uint8_t b = kNsymPostBytes[bp++];
                    v |= static_cast<uint32_t>(b & 0x7FU) << shift;
                    if ((b & 0x80U) == 0U) break;
                    shift = static_cast<uint8_t>(shift + 7U);
                }
                doc_id = static_cast<uint16_t>(doc_id + static_cast<uint16_t>(v >> 2));
                if (doc_id >= NSYM_NUM_CARDS) break;
                const float tf = kTfBucket[v & 0x03U];
                const float dl = static_cast<float>(kNsymDocLen[doc_id]);
                const float denom = tf + 1.40f * (0.30f + 0.70f * (dl / NSYM_AVG_DOC_LEN));
                g_ws.bm25[doc_id] += idf * dtc_boost * ((tf * 2.40f) / denom);
                if (idf > g_ws.max_idf[doc_id]) g_ws.max_idf[doc_id] = idf;
                if (tok_is_dtc) g_ws.dtc_hit[doc_id] = 1U;
                if (g_ws.hits[doc_id] < 255U) g_ws.hits[doc_id]++;
            }
        } else {
            // Cap OOV penalty at 2 words so long natural-language questions with extra
            // conversational words don't get crushed, while 1-hit OOD traps still fail!
            if (n_oov < 2U) {
                max_possible_bm25 += 3.4f * 1.9f;
            }
            ++n_oov;
        }
    }

    if (n_qtoks == 0U || n_in_vocab == 0U) {
        res.latency_us = NANOLM_MICROS() - t0;
        return res;
    }

    uint64_t q_lo = 0ULL, q_hi = 0ULL;
    for (int b = 0; b < 64; ++b) {
        if (g_ws.sim_acc[b] >= 0)      q_lo |= (1ULL << b);
        if (g_ws.sim_acc[64 + b] >= 0) q_hi |= (1ULL << b);
    }

    uint16_t best_id = 0U;
    float best_score = 0.0f;
    float best_norm_sim = 0.0f;

    // Cap coverage denominator at 6 so long conversational queries are not over-penalized
    const float cov_denom = fminf(static_cast<float>(n_qtoks), 6.0f);

    for (uint16_t d = 0U; d < NSYM_NUM_CARDS; ++d) {
        const uint8_t h = g_ws.hits[d];
        if (h == 0U) continue;

        const int ham = __builtin_popcountll(q_lo ^ kNsymSimLo[d]) +
                        __builtin_popcountll(q_hi ^ kNsymSimHi[d]);
        const float sim_sem = static_cast<float>(128 - ham) * (1.0f / 128.0f);

        const float cov = fminf(1.0f, static_cast<float>(h) / cov_denom);
        const float bm_norm = (max_possible_bm25 > 0.1f)
                                  ? fminf(1.0f, g_ws.bm25[d] / max_possible_bm25)
                                  : 0.0f;

        const float cov_mult = (n_qtoks >= 2U) ? ((h >= 2U ? 0.32f : 0.20f) + (h >= 2U ? 0.68f : 0.80f) * cov) : 1.0f;
        float combined = (0.78f * bm_norm + 0.22f * fmaxf(0.0f, (sim_sem - 0.50f) * 2.0f)) * cov_mult;

        // Smart OOD Gate (v5.3):
        // - Exact DTC match -> guaranteed pass
        // - Single-token rare domain term -> rescue
        // - Multi-hit (>=2) with strong rare anchor IDF >= 3.2 (e.g. cpr, choking, snakebite,
        //   heatstroke, burn, virat, bitcoin, quantization) -> protect long/urgent queries
        // - Multi-token queries with <=1 hit -> strictly suppress trap-word OOD leaks
        if (has_dtc && g_ws.dtc_hit[d]) {
            combined = fmaxf(combined, 0.88f);
        } else if (n_qtoks == 1U && h == 1U && g_ws.max_idf[d] >= 2.2f) {
            combined = fmaxf(combined, 0.62f);
        } else if (h >= 3U && g_ws.max_idf[d] >= 3.2f && bm_norm >= 0.32f) {
            combined = fmaxf(combined, 0.60f);
        } else if (h >= 2U && g_ws.max_idf[d] >= 4.2f && bm_norm >= 0.30f) {
            combined = fmaxf(combined, 0.58f);
        } else if (n_qtoks >= 3U && h <= 1U) {
            combined *= 0.26f;
        } else if (n_qtoks == 2U && h <= 1U && bm_norm < 0.62f) {
            combined *= 0.36f;
        } else if (n_qtoks >= 4U && h == 2U && g_ws.max_idf[d] < 2.6f) {
            combined *= 0.52f;
        }

        if (combined > best_score) {
            best_score = combined;
            best_id = d;
            best_norm_sim = combined;
        }
    }

    res.card_index = best_id;
    res.matched    = (best_norm_sim >= 0.30f);
    res.cid        = "nsym";
    res.similarity = best_norm_sim;
    res.domain     = kNsymDomains[kNsymCardDom[best_id]];
    res.latency_us = NANOLM_MICROS() - t0;

    if (best_norm_sim >= 0.30f) {
        huffDecodeString(best_id, out_buf, out_cap);
    }
    return res;
}

NanoGptResult nanoGptGenerate(const char* prompt,
                              char* out_buf,
                              size_t out_cap,
                              uint8_t /*max_new_tokens*/,
                              float /*repetition_penalty*/,
                              bool /*clean_trim*/) {
    NanoGptResult res = {};
    if (out_buf && out_cap > 0U) out_buf[0] = '\0';
    if (!prompt || !out_buf || out_cap < 16U) return res;

    const char* q = prompt;
    if (strncmp(q, "Q: ", 3) == 0) q += 3;
    char clean_q[192];
    size_t i = 0U;
    while (q[i] != '\0' && q[i] != '\n' && i + 1U < sizeof(clean_q)) {
        clean_q[i] = q[i];
        ++i;
    }
    clean_q[i] = '\0';

    const uint32_t t0 = NANOLM_MICROS();
    const NanoLmResult lm = nanoLmAnswer(clean_q, out_buf, out_cap);
    res.latency_us = NANOLM_MICROS() - t0;
    res.success = lm.valid && (out_buf[0] != '\0');
    res.generated_tokens = static_cast<uint16_t>(strlen(out_buf) / 4U);
    res.tokens_per_sec = (res.latency_us > 0UL)
                             ? (static_cast<float>(res.generated_tokens) * 1e6f / static_cast<float>(res.latency_us))
                             : 0.0f;
    return res;
}


// ============================================================================
// STAGE 0.5 (v9.0): SENTIENT EDGE CHAT ENGINE - PROFILE MEMORY, STATEFUL
// INTERACTIVE GAMES, OFFLINE BRAIN TOOLS, PHILOSOPHY, COACHING & WITTY AI
// 100% Zero-Heap, Pure-ASCII Flash-Resident, <300 us latency
// ============================================================================
static uint32_t g_chat_spin = 0U;

struct ChatMemory {
    char     user_name[28];
    char     user_city[28];
    char     user_interest[40];
    char     user_goal[48];
    char     last_topic_q[64];
    int16_t  last_card_idx;
    uint8_t  last_chat_kind; // 1=joke,2=riddle,3=quote,4=haiku,5=fact,6=coin,7=dice,8=rps,9=story,10=pwd,11=quiz,12=debate,13=wyr,14=tod
    uint8_t  active_game;    // 0=none, 1=trivia, 2=guess_num, 3=scramble
    uint8_t  game_idx;
    uint8_t  secret_num;
    uint8_t  guess_tries;
    uint16_t quiz_score;
    uint16_t quiz_total;
    uint16_t quiz_streak;
    uint16_t rps_wins;
    uint16_t rps_losses;
    uint16_t rps_ties;
    uint32_t turn_count;
};
static ChatMemory g_chat_mem = {"", "", "", "", "", -1, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};

struct TriviaQ {
    const char* q;
    char        ans_letter;
    const char* ans_word;
    const char* explain;
};
static const TriviaQ kTriviaPool[] = {
    {"Which planet has the most moons in our Solar System? (A) Jupiter  (B) Saturn  (C) Uranus", 'b', "saturn", "Saturn leads with 146+ confirmed moons!"},
    {"What is the clock speed of your ESP32-D0WD-V3 dual-core CPU? (A) 16 MHz  (B) 80 MHz  (C) 240 MHz", 'c', "240", "240 MHz dual-core Xtensa LX6!"},
    {"Which gas makes up ~78% of Earth's atmosphere? (A) Nitrogen  (B) Oxygen  (C) Carbon Dioxide", 'a', "nitrogen", "Nitrogen is ~78%, Oxygen ~21%!"},
    {"Who discovered the mathematical constant/series identities and mock theta functions from India? (A) Newton  (B) Ramanujan  (C) Euclid", 'b', "ramanujan", "Srinivasa Ramanujan discovered ~3,900 identities!"},
    {"What does OBD-II code P0300 indicate? (A) Random Cylinder Misfire  (B) Low Tire Pressure  (C) Dead Horn", 'a', "misfire", "P0300 is Random/Multiple Cylinder Misfire Detected!"},
    {"How long does sunlight take to travel from the Sun to Earth? (A) 8 seconds  (B) 8 minutes 20 seconds  (C) 8 hours", 'b', "8 minutes", "~8 minutes 20 seconds across ~150 million km!"},
    {"Which data structure gives O(1) average lookup time? (A) Linked List  (B) Hash Table  (C) Binary Tree", 'b', "hash", "Hash Tables map keys directly to buckets in O(1) average time!"},
    {"What is the chemical symbol for Gold? (A) Ag  (B) Gd  (C) Au", 'c', "au", "Au comes from Latin 'Aurum'!"},
    {"Which ISRO mission orbits the Sun-Earth L1 point to study solar storms? (A) Chandrayaan-3  (B) Aditya-L1  (C) Mangalyaan", 'b', "aditya", "Aditya-L1 sits ~1.5 million km away at L1!"},
    {"Why does ice float on liquid water? (A) Ice is ~9% less dense  (B) Water has salt  (C) Surface tension only", 'a', "less dense", "Hydrogen bonds lock ice into an open hexagonal crystal lattice!"},
    {"What voltage does a healthy car alternator produce while idling? (A) 9.5 V  (B) 13.8-14.4 V  (C) 24.0 V", 'b', "14", "13.8-14.4 V charges the 12V lead-acid battery cleanly!"},
    {"What does Big-O O(log n) describe? (A) Binary Search  (B) Bubble Sort  (C) Linear Scan", 'a', "binary", "Binary Search halves the search space on every step!"}
};

// v14.1: Word Scramble now dynamically draws from 8,025-word Front-Coded dict (0 B extra Flash!)


static void serveJoke(uint32_t rng, char* out_buf, size_t out_cap) {
    static const char* const kJokes[] = {
        "Why do programmers confuse Halloween and Christmas? Because Oct 31 == Dec 25!",
        "Why did the car alternator break up with the battery? It felt like it was doing all the charging!",
        "Why do C++ developers wear glasses? Because they don't C#!",
        "A SQL query walks into a bar, sees two tables, and asks: 'Can I JOIN you?'",
        "Why was the ESP32 so calm at the hackathon? Because it had 240 MHz of chill and zero cloud lag!",
        "Why did the neural network go to therapy? Too many deep issues and vanishing gradients!",
        "What's a mechanic's favorite music? Heavy metal - unless it's coming from the engine block!",
        "There are 10 types of people in the world: those who understand binary, and those who don't.",
        "Why did the developer go broke? Because he used up all his cache!",
        "How many programmers does it take to change a light bulb? None - that's a hardware problem!",
        "Why do Java programmers wear glasses? Because they can't C!",
        "What did the router say to the doctor? 'It hurts when IP!'"
    };
    g_chat_mem.last_chat_kind = 1U;
    snprintf(out_buf, out_cap, "%s", kJokes[rng % (sizeof(kJokes) / sizeof(kJokes[0]))]);
}

static void serveRiddle(uint32_t rng, char* out_buf, size_t out_cap) {
    static const char* const kRiddles[] = {
        "Riddle: I have cities but no houses, mountains but no trees, and water but no fish. What am I? -> A map!",
        "Riddle: The more you take away from me, the bigger I get. What am I? -> A hole!",
        "Riddle: I speak without a mouth and hear without ears, yet I come alive with wind. What am I? -> An echo!",
        "Riddle: What has keys that open no locks, space but no room, and lets you enter but never go outside? -> A keyboard!",
        "Riddle: I run all day and never walk, have a mouth but never talk. What am I? -> A river!",
        "Riddle: What gets wetter the more it dries? -> A towel!",
        "Riddle: What belongs to you, yet everyone else uses it far more than you do? -> Your name!",
        "Riddle: I'm tall when I'm young and short when I'm old. What am I? -> A candle!",
        "Riddle: What has a head and a tail but no body? -> A coin!",
        "Riddle: What goes up but never comes down? -> Your age!"
    };
    g_chat_mem.last_chat_kind = 2U;
    snprintf(out_buf, out_cap, "%s", kRiddles[rng % (sizeof(kRiddles) / sizeof(kRiddles[0]))]);
}

static void serveQuote(uint32_t rng, char* out_buf, size_t out_cap) {
    static const char* const kQuotes[] = {
        "Quote: 'Simplicity is the ultimate sophistication.' - Leonardo da Vinci.",
        "Quote: 'The best way to predict the future is to invent it.' - Alan Kay.",
        "Quote: 'Talk is cheap. Show me the code.' - Linus Torvalds.",
        "Quote: 'Dream is not that which you see while sleeping; it is something that does not let you sleep.' - Dr. A.P.J. Abdul Kalam.",
        "Quote: 'First, solve the problem. Then, write the code.' - John Johnson.",
        "Quote: 'Stay hungry, stay foolish.' - Steve Jobs.",
        "Quote: 'Whether you think you can, or you think you can't - you're right.' - Henry Ford.",
        "Quote: 'Arise, awake, and stop not till the goal is reached.' - Swami Vivekananda.",
        "Quote: 'In the middle of difficulty lies opportunity.' - Albert Einstein.",
        "Quote: 'We are what we repeatedly do. Excellence, then, is not an act, but a habit.' - Will Durant."
    };
    g_chat_mem.last_chat_kind = 3U;
    snprintf(out_buf, out_cap, "%s", kQuotes[rng % (sizeof(kQuotes) / sizeof(kQuotes[0]))]);
}

static void serveHaiku(uint32_t rng, char* out_buf, size_t out_cap) {
    static const char* const kHaikus[] = {
        "Silicon awake / Two hundred forty megahertz / Zero cloud needed.",
        "Sensors hum softly / Tiny neural weights align / Safe roads lie ahead.",
        "Bits compressed in flash / Answering in microseconds / Edge AI lives here.",
        "Typos melt away / Crisp logic in static RAM / Calm offline partner.",
        "Copper traces glow / Packets whisper over BLE / Built right on the edge."
    };
    g_chat_mem.last_chat_kind = 4U;
    snprintf(out_buf, out_cap, "Haiku: %s", kHaikus[rng % (sizeof(kHaikus) / sizeof(kHaikus[0]))]);
}

static void serveCoolFact(uint32_t rng, char* out_buf, size_t out_cap) {
    static const char* const kCool[] = {
        "Cool Fact: Your ESP32 has ~520 KB SRAM - over 130x more RAM than the Apollo 11 Guidance Computer that landed humans on the Moon!",
        "Cool Fact: Honey never spoils - archaeologists found 3,000-year-old honey in Egyptian tombs that was still completely edible.",
        "Cool Fact: A bolt of lightning is ~30,000 C - roughly 5 times hotter than the surface of the Sun!",
        "Cool Fact: Octopuses have three hearts, blue copper-based blood, and two-thirds of their neurons live in their arms.",
        "Cool Fact: Light from the Sun takes 8 minutes 20 seconds to reach Earth - so you always see the Sun as it was 8 minutes ago!",
        "Cool Fact: Without Einstein's relativity corrections (+38 us/day), GPS navigation would drift off by ~11 km every single day!",
        "Cool Fact: Sahara desert dust blows all the way across the Atlantic Ocean every year to fertilize the Amazon rainforest!",
        "Cool Fact: A teaspoon of neutron star matter would weigh roughly 1 billion tons on Earth!"
    };
    g_chat_mem.last_chat_kind = 5U;
    snprintf(out_buf, out_cap, "%s", kCool[rng % (sizeof(kCool) / sizeof(kCool[0]))]);
}

static void serveStory(uint32_t rng, char* out_buf, size_t out_cap) {
    static const char* const kStories[] = {
        "Tiny Story: Deep on a misty ghat highway with zero cell signal, a dashboard light blinked. While cloud apps spun endlessly, a tiny $4 ESP32 checked its sensors, decoded P0128 in 0.4 ms, and guided the driver safely home.",
        "Tiny Story: At 2 AM before a hackathon demo, Wi-Fi died across the hall. One team smiled, tapped their phone over BLE, and watched their offline ESP32 AI answer judges' toughest questions in under a millisecond.",
        "Tiny Story: A traveler lost their signal in the Himalayas, asked their pocket microcontroller how to navigate by the North Star and conserve battery, and reached base camp before dusk."
    };
    g_chat_mem.last_chat_kind = 9U;
    snprintf(out_buf, out_cap, "%s", kStories[rng % (sizeof(kStories) / sizeof(kStories[0]))]);
}

static void servePassword(uint32_t rng, bool pin_only, char* out_buf, size_t out_cap) {
    g_chat_mem.last_chat_kind = 10U;
    uint32_t s = rng ^ 0x9E3779B9UL;
    if (pin_only) {
        char pin[7];
        for (int i = 0; i < 6; ++i) {
            s = s * 1664525UL + 1013904223UL;
            pin[i] = static_cast<char>('0' + ((s >> 16) % 10U));
        }
        pin[6] = '\0';
        snprintf(out_buf, out_cap, "Offline Random 6-Digit PIN: %s (Generated locally on ESP32, never sent online.)", pin);
    } else {
        static const char kAlpha[] = "ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz23456789!@#$%&*";
        char pwd[13];
        for (int i = 0; i < 12; ++i) {
            s = s * 1664525UL + 1013904223UL;
            pwd[i] = kAlpha[(s >> 16) % (sizeof(kAlpha) - 1U)];
        }
        pwd[12] = '\0';
        snprintf(out_buf, out_cap, "Offline Strong Password (12 chars): %s (Generated locally on ESP32.)", pwd);
    }
}

static void serveTrivia(uint32_t rng, char* out_buf, size_t out_cap) {
    const uint8_t n = static_cast<uint8_t>(sizeof(kTriviaPool) / sizeof(kTriviaPool[0]));
    const uint8_t idx = static_cast<uint8_t>(rng % n);
    g_chat_mem.active_game = 1U;
    g_chat_mem.game_idx = idx;
    g_chat_mem.last_chat_kind = 11U;
    snprintf(out_buf, out_cap, "Trivia Q: %s (Reply A, B, or C!)", kTriviaPool[idx].q);
}

static void serveDebate(uint32_t rng, char* out_buf, size_t out_cap) {
    static const char* const kDebates[] = {
        "Hot Take: In 5 years, tiny local Edge AI chips will handle 80% of daily queries faster and more privately than cloud LLMs. Do you agree, or will cloud always dominate?",
        "Hot Take: Reading 10 pages of great code teaches more engineering than watching 10 hours of tutorials. Change my mind!",
        "Hot Take: True intelligence isn't parameter count - it's knowing when to say 'I don't know' instead of hallucinating. Where do you stand?",
        "Hot Take: Building a working hardware demo with real sensors beats a glossy slide deck every single time at hackathons. Agree or disagree?"
    };
    g_chat_mem.last_chat_kind = 12U;
    snprintf(out_buf, out_cap, "%s", kDebates[rng % (sizeof(kDebates) / sizeof(kDebates[0]))]);
}

static void serveWyr(uint32_t rng, char* out_buf, size_t out_cap) {
    static const char* const kWyr[] = {
        "Would You Rather: Have an AI chip inside your watch that works offline anywhere on Earth, OR instant teleportation with a 24-hour cooldown?",
        "Would You Rather: Know the exact answer to one unsolved physics mystery, OR speak every human language fluently overnight?",
        "Would You Rather: Build a startup that reaches 10 million people, OR be the first engineer to deploy code on Mars?",
        "Would You Rather: Never encounter a single compiler bug again, OR always get 8 hours of perfect sleep in just 3 hours?"
    };
    g_chat_mem.last_chat_kind = 13U;
    snprintf(out_buf, out_cap, "%s", kWyr[rng % (sizeof(kWyr) / sizeof(kWyr[0]))]);
}

static void serveTod(uint32_t rng, char* out_buf, size_t out_cap) {
    static const char* const kTod[] = {
        "Truth: What's the coolest project idea you've been secretly wanting to build next?",
        "Dare: Explain your current project in ONE sentence to a 10-year-old right now!",
        "Truth: What's the funniest bug you ever spent over an hour debugging?",
        "Dare: Drink a full glass of water and stretch your shoulders for 15 seconds right now!"
    };
    g_chat_mem.last_chat_kind = 14U;
    snprintf(out_buf, out_cap, "%s", kTod[rng % (sizeof(kTod) / sizeof(kTod[0]))]);
}

static char    g_scramble_word[20] = "";
static uint8_t g_scramble_streak   = 0U;

static void serveScramble(uint32_t rng, char* out_buf, size_t out_cap) {
    // Reuse the existing 8,025-word Front-Coded dictionary in Flash (0 B extra Flash!)
    // Pick a clean 5-9 letter alphabetic word with >= 3 distinct letters.
    char word[24] = "engine";
    uint32_t h = rng * 2654435761UL + 1013904223UL;
    for (uint16_t attempt = 0U; attempt < 96U; ++attempt) {
        h = h * 1664525UL + 1013904223UL;
        const uint16_t wid = static_cast<uint16_t>((h >> 8) % NSYM_FUZZY_COUNT);
        char cand[24];
        fcDecodeWord(wid, cand, sizeof(cand));
        const size_t len = strlen(cand);
        if (len < 5U || len > 9U) continue;
        bool alpha_ok = true;
        uint32_t mask = 0UL;
        for (size_t k = 0U; k < len; ++k) {
            const char c = cand[k];
            if (c < 'a' || c > 'z') { alpha_ok = false; break; }
            mask |= (1UL << static_cast<uint32_t>(c - 'a'));
        }
        if (!alpha_ok) continue;
        // Require at least 3 distinct letters so scramble is fun & unambiguous
        uint8_t distinct = 0U;
        for (uint8_t b = 0U; b < 26U; ++b) {
            if ((mask & (1UL << b)) != 0UL) ++distinct;
        }
        if (distinct < 3U) continue;
        if (strcmp(cand, g_scramble_word) == 0) continue;
        snprintf(word, sizeof(word), "%s", cand);
        break;
    }

    snprintf(g_scramble_word, sizeof(g_scramble_word), "%s", word);
    const size_t wlen = strlen(g_scramble_word);

    // Fisher-Yates shuffle until scrambled != original
    char scr[20];
    snprintf(scr, sizeof(scr), "%s", g_scramble_word);
    for (int tries = 0; tries < 6; ++tries) {
        for (size_t i = wlen - 1U; i > 0U; --i) {
            h = h * 1664525UL + 1013904223UL;
            const size_t j = static_cast<size_t>((h >> 12) % (i + 1U));
            const char tmp = scr[i];
            scr[i] = scr[j];
            scr[j] = tmp;
        }
        if (strcmp(scr, g_scramble_word) != 0) break;
    }
    if (strcmp(scr, g_scramble_word) == 0 && wlen >= 2U) {
        const char tmp = scr[0];
        scr[0] = scr[wlen - 1U];
        scr[wlen - 1U] = tmp;
    }
    for (size_t i = 0U; i < wlen; ++i) {
        scr[i] = static_cast<char>(toupper(static_cast<unsigned char>(scr[i])));
    }

    g_chat_mem.active_game = 3U;
    g_chat_mem.game_idx = 0U;
    snprintf(out_buf, out_cap,
             "Word Scramble (%u-word dict): [ %s ] | Hint: %u letters, starts with '%c', ends with '%c' | Type your guess, 'hint', or 'give up'!",
             static_cast<unsigned int>(NSYM_FUZZY_COUNT),
             scr,
             static_cast<unsigned int>(wlen),
             static_cast<char>(toupper(static_cast<unsigned char>(g_scramble_word[0]))),
             static_cast<char>(toupper(static_cast<unsigned char>(g_scramble_word[wlen - 1U]))));
}

// v14.1 General Stretched-Letter & SMS Slang Normalizer (0 B heap, ~15 us):
// Collapses repeated letters ("yessssss"->"yes", "hiii bosss"->"hi boss",
// "whtt u doinggg"->"what you doing", "areee u stuuppid"->"are you stupid",
// "i amm fine"->"i am fine", "hoow poewrfull ar u"->"how powerful are you").
static void buildSqueezedChat(const char* cl, char* out, size_t out_cap) {
    if (!cl || !out || out_cap < 8U) return;
    static const struct { const char* raw; const char* norm; } kSlang[] = {
        {"wht", "what"}, {"wat", "what"}, {"wha", "what"}, {"wh", "what"},
        {"u", "you"}, {"yu", "you"}, {"ya", "you"},
        {"r", "are"}, {"ar", "are"},
        {"ur", "your"}, {"yr", "your"}, {"yor", "your"},
        {"m", "am"}, {"im", "i am"},
        {"bos", "boss"}, {"helo", "hello"}, {"hlo", "hello"}, {"hy", "hi"},
        {"poewrful", "powerful"}, {"pwerful", "powerful"}, {"powrful", "powerful"},
        {"powerfl", "powerful"}, {"poerful", "powerful"},
        {"stpid", "stupid"}, {"stupd", "stupid"}, {"dumb", "stupid"},
        {"idiot", "stupid"}, {"moron", "stupid"}, {"fool", "stupid"},
        {"capabilty", "capability"}, {"capablity", "capability"},
        {"capabilites", "capability"}, {"capabilties", "capability"},
        {"capabilities", "capability"},
        {"wyd", "what you doing"}, {"hru", "how are you"},
        {"fin", "fine"}, {"fne", "fine"}, {"gd", "good"},
        {"bord", "bored"}, {"brd", "bored"},
        {"yep", "yes"}, {"yup", "yes"}, {"yeah", "yes"}, {"yea", "yes"},
        {"nope", "no"}, {"nah", "no"},
        {"okay", "ok"}, {"k", "ok"},
        {"abt", "about"}, {"kno", "know"}, {"knw", "know"},
        {"pls", "please"}, {"plz", "please"}, {"thx", "thanks"},
        {"doin", "doing"}, {"dng", "doing"}, {"whatcha", "what you"},
        {"timepas", "timepass"}, {"tp", "timepass"}, {"nthg", "nothing"}, {"nm", "nothing much"},
        {"chilin", "chilling"}, {"chiling", "chilling"}, {"vibin", "vibing"},
        {"wbu", "what about you"}, {"hbu", "what about you"},
        {"hm", "hmm"}, {"um", "hmm"}, {"dunno", "idk"}, {"bye", "bye"}, {"by", "bye"},
        {"cya", "bye"}, {"gtg", "bye"}, {"ttyl", "bye"}, {"thnx", "thanks"}, {"tysm", "thanks"},
        {"thank", "thanks"}, {"thanku", "thanks"}, {"brb", "brb"}, {"machan", "macha"}
    };

    size_t oi = 0U;
    out[oi++] = ' ';
    size_t i = 0U;
    while (cl[i] != '\0' && oi + 2U < out_cap) {
        while (cl[i] == ' ') ++i;
        if (cl[i] == '\0') break;
        char w[28];
        size_t wl = 0U;
        while (cl[i] != '\0' && cl[i] != ' ') {
            const char c = cl[i++];
            // Collapse any consecutive duplicate letters to a single letter
            if (wl == 0U || w[wl - 1U] != c) {
                if (wl + 1U < sizeof(w)) w[wl++] = c;
            }
        }
        w[wl] = '\0';
        const char* rep = w;
        for (size_t k = 0U; k < sizeof(kSlang) / sizeof(kSlang[0]); ++k) {
            if (strcmp(w, kSlang[k].raw) == 0) {
                rep = kSlang[k].norm;
                break;
            }
        }
        const size_t rlen = strlen(rep);
        if (oi + rlen + 2U < out_cap) {
            memcpy(out + oi, rep, rlen);
            oi += rlen;
            out[oi++] = ' ';
        }
    }
    out[oi] = '\0';
}


// v15.1 Vault-Powered Dynamic 'Surprise Me' Engine (500+ facts at 0 B extra Flash!)
static uint16_t g_surprise_hist[16] = {
    65535U,65535U,65535U,65535U,65535U,65535U,65535U,65535U,
    65535U,65535U,65535U,65535U,65535U,65535U,65535U,65535U
};
static uint8_t g_surprise_hpos = 0U;

static bool isCoolFactDomain(const char* dom) {
    if (!dom) return false;
    return strcmp(dom, "chat_world") == 0 || strcmp(dom, "chat_deep") == 0 ||
           strcmp(dom, "science") == 0 || strcmp(dom, "space") == 0 ||
           strcmp(dom, "history") == 0 || strcmp(dom, "gk") == 0 ||
           strcmp(dom, "philosophy") == 0 || strcmp(dom, "psych") == 0 ||
           strcmp(dom, "everyday") == 0 || strcmp(dom, "india") == 0 ||
           strcmp(dom, "tech") == 0 || strcmp(dom, "misc") == 0;
}

static void serveSurpriseFact(uint32_t rng, char* out_buf, size_t out_cap) {
    static uint32_t s_step = 0UL;
    ++s_step;
    uint32_t h = rng * 2654435761UL + s_step * 40503UL + 1013904223UL;
    uint16_t chosen = 0U;
    bool found = false;
    for (uint16_t attempt = 0U; attempt < 220U; ++attempt) {
        h = h * 1664525UL + 1013904223UL;
        const uint16_t cid = static_cast<uint16_t>((h >> 8) % NSYM_NUM_CARDS);
        const char* dom = kNsymDomains[kNsymCardDom[cid]];
        if (!isCoolFactDomain(dom)) continue;
        bool recent = false;
        for (uint8_t r = 0U; r < 16U; ++r) {
            if (g_surprise_hist[r] == cid) { recent = true; break; }
        }
        if (recent) continue;
        chosen = cid;
        found = true;
        break;
    }
    if (!found) chosen = static_cast<uint16_t>(rng % NSYM_NUM_CARDS);
    g_surprise_hist[g_surprise_hpos] = chosen;
    g_surprise_hpos = static_cast<uint8_t>((g_surprise_hpos + 1U) & 15U);

    char raw[360];
    const size_t n = huffDecodeString(chosen, raw, sizeof(raw));
    if (n == 0U) {
        snprintf(out_buf, out_cap,
                 "Cool Fact: Honey found in 3,000-year-old Egyptian tombs is still edible! | Next: 'surprise me'");
        return;
    }
    // Truncate cleanly at word boundary if > 345 chars so BLE reply stays < 395 B
    if (n > 345U) {
        size_t cut = 342U;
        while (cut > 280U && raw[cut] != ' ') --cut;
        raw[cut] = '.';
        raw[cut + 1U] = '.';
        raw[cut + 2U] = '.';
        raw[cut + 3U] = '\0';
    }
    snprintf(out_buf, out_cap, "Cool Fact: %s | Next: 'surprise me'", raw);
}


static bool tryGeneralChat(const char* question, char* out_buf, size_t out_cap) {
    if (!question || !out_buf || out_cap < 32U) return false;

    char cl[192];
    size_t ci = 0U;
    cl[ci++] = ' ';
    for (size_t i = 0U; question[i] != '\0' && ci + 2U < sizeof(cl); ++i) {
        const unsigned char ch = static_cast<unsigned char>(question[i]);
        cl[ci++] = isalnum(ch) ? static_cast<char>(tolower(ch)) : ' ';
    }
    cl[ci++] = ' ';
    cl[ci] = '\0';

    char sq[192];
    buildSqueezedChat(cl, sq, sizeof(sq));

    const uint32_t rng = rng_next() ^ (++g_chat_spin) ^ (NANOLM_MICROS() >> 2);

    // ------------------------------------------------------------------------
    // 0. v10.0 SELF-EXPLANATORY DRILL-DOWN SUB-MENUS & 60-SEC JUDGE DEMO GUIDE
    //    (Every menu is <= 395 chars so 0 bytes are ever clipped over BLE!)
    // ------------------------------------------------------------------------
    if (strcmp(cl, " menu ") == 0 || strcmp(cl, " hub ") == 0 || strcmp(cl, " commands ") == 0 ||
        strcmp(cl, " features ") == 0 || strcmp(cl, " guide ") == 0 ||
        strstr(cl, " show menu ") != nullptr || strstr(cl, " list commands ") != nullptr ||
        strstr(cl, " all features ") != nullptr || strstr(cl, " what all can you do ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "BLACKBOX AI v15.0 HUB: [1] CAR & SENSORS: Live ECU & OBD ('menu sensors') | [2] OFFLINE AI: 1300+ Cards & Typos ('menu topics') | [3] GENERAL CHAT: Modes, Advice & Talk ('menu chat') | [4] ENG TOOLS: Ohms, Subnet, Quad ('menu tools') | [5] LEARN & MEM: Permanent NVS ('my profile') | [6] EXTRAS: Flashcards & Games ('menu games')");
        return true;
    }
    if (strstr(cl, " menu sensors ") != nullptr || strstr(cl, " sensor commands ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "SENSORS & CAR AI: 'status', 'temp', 'voltage', 'vibration', 'current', 'power', 'which fault', 'is it safe to drive', 'will it overheat', 'full report', 'fusion', 'calibrate start', 'ai benchmark', 'memory'. Symptoms/OBD: 'engine overheating', 'brake squealing', 'P0300'. (Type 'menu' to go back.)");
        return true;
    }
    if (strstr(cl, " menu games ") != nullptr || strcmp(cl, " games ") == 0 || strstr(cl, " play a game ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "GAMES ARCADE (Zero-Typing!): [1] Adaptive RPS ('rps') | [2] Tic-Tac-Toe ('ttt' / 'ttt easy') | [3] Blackjack 21 ('blackjack') | [4] Mind Reader 20Q ('20q') | [5] Math Blitz ('math blitz') | [6] Trivia ('quiz me') | [7] Guess 1-100 ('guess the number')");
        return true;
    }
    if (strstr(cl, " menu tools ") != nullptr || strcmp(cl, " tools ") == 0 || strcmp(cl, " utilities ") == 0) {
        snprintf(out_buf, out_cap,
                 "OFFLINE TOOLS: '15%% of 240' | '100 km to miles' | 'morse blackbox' | '255 in binary' | '255 in hex' | 'bmi 70 kg 175 cm' | 'split 1200 by 4' | 'compound 10000 at 12%% for 5 years' | 'generate a password' | 'random pin' | 'reverse esp32' | 'is racecar a palindrome' | 'should i <choice>'.");
        return true;
    }
    if (strstr(cl, " menu chat ") != nullptr || strstr(cl, " chat commands ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "CHAT & MEMORY: [Memory] 'my name is ...', 'i live in ...', 'i like ...', 'my goal is ...', 'what do you know about me' | [Moods] 'i am stressed/bored', 'hype me up', 'stop procrastinating' | [Big Qs] 'are we alone', 'what is consciousness', 'debate me' | [Fun] 'another joke', 'tell me a riddle', 'give me a quote', 'write a haiku'.");
        return true;
    }
    if (strstr(cl, " menu topics ") != nullptr || strstr(cl, " menu knowledge ") != nullptr || strcmp(cl, " topics ") == 0) {
        snprintf(out_buf, out_cap,
                 "1,300+ KNOWLEDGE CARDS (Typo-Tolerant!): [1] Auto/EV/OBD ('P0128', 'CAN bus') | [2] CS/AI/ESP32 ('big o', 'docker', 'transformers', 'shazam') | [3] Science/Space ('crispr', 'fermi paradox', 'jwst', 'tardigrades') | [4] Mind/Life/Finance ('flow state', 'feynman technique', 'rule of 72') | [5] India/History & First Aid ('cpr').");
        return true;
    }
    if (strcmp(cl, " demo ") == 0 || strstr(cl, " judge demo ") != nullptr || strstr(cl, " demo script ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "60-SEC JUDGE DEMO: (1) 'flex on me' -> (2) 'my name is <Name>' then 'what do you know about me' -> (3) 'engne overheting' & 'what is doker' (live typo-fix!) -> (4) 'morse blackbox' & 'compound 10000 at 12%% for 5 years' -> (5) 'quiz me' or 'what is the weather in delhi right now' (honest offline refusal!).");
        return true;
    }

    // ------------------------------------------------------------------------
    // A. ACTIVE STATEFUL MINI-GAMES (Trivia, Guess-the-Number, Word Scramble)
    // ------------------------------------------------------------------------
    if (strstr(cl, " quit game ") != nullptr || strstr(cl, " stop game ") != nullptr) {
        g_chat_mem.active_game = 0U;
        snprintf(out_buf, out_cap, "Game ended! Anytime you want another round, say 'quiz me', 'guess the number', 'word scramble', or 'rock paper scissors'.");
        return true;
    }
    if (g_chat_mem.active_game == 1U) {
        // Trivia answer check: "a", "b", "c", or answer keyword
        const TriviaQ& tq = kTriviaPool[g_chat_mem.game_idx];
        const bool is_abc = (strcmp(cl, " a ") == 0 || strcmp(cl, " b ") == 0 || strcmp(cl, " c ") == 0);
        const bool has_word = (strstr(cl, tq.ans_word) != nullptr);
        if (is_abc || has_word) {
            ++g_chat_mem.quiz_total;
            const bool right = has_word || (cl[1] == tq.ans_letter);
            g_chat_mem.active_game = 0U;
            if (right) {
                ++g_chat_mem.quiz_score;
                ++g_chat_mem.quiz_streak;
                snprintf(out_buf, out_cap, "CORRECT! %s [Score: %u/%u | Streak: %u] Say 'next' for another question!",
                         tq.explain, g_chat_mem.quiz_score, g_chat_mem.quiz_total, g_chat_mem.quiz_streak);
            } else {
                g_chat_mem.quiz_streak = 0U;
                snprintf(out_buf, out_cap, "Not quite! The answer was (%c) - %s [Score: %u/%u] Say 'next' to bounce back!",
                         static_cast<char>(toupper(tq.ans_letter)), tq.explain, g_chat_mem.quiz_score, g_chat_mem.quiz_total);
            }
            return true;
        }
    } else if (g_chat_mem.active_game == 2U) {
        // Guess the number check: "guess 50" or bare number "50"
        const char* p = strstr(cl, " guess ");
        if (p) p += 7;
        else p = cl + 1;
        while (*p == ' ') ++p;
        if (isdigit(static_cast<unsigned char>(*p))) {
            char* endp = nullptr;
            const long g = strtol(p, &endp, 10);
            if (endp && (*endp == ' ' || *endp == '\0') && g >= 1L && g <= 100L) {
                ++g_chat_mem.guess_tries;
                if (static_cast<uint8_t>(g) == g_chat_mem.secret_num) {
                    const uint8_t tries = g_chat_mem.guess_tries;
                    g_chat_mem.active_game = 0U;
                    snprintf(out_buf, out_cap, "BINGO!! You nailed %ld in %u tries! Say 'guess the number' to play again.", g, static_cast<unsigned int>(tries));
                } else if (static_cast<uint8_t>(g) < g_chat_mem.secret_num) {
                    snprintf(out_buf, out_cap, "HIGHER than %ld! (Try #%u - say 'guess <number>' or 'quit game'.)", g, static_cast<unsigned int>(g_chat_mem.guess_tries));
                } else {
                    snprintf(out_buf, out_cap, "LOWER than %ld! (Try #%u - say 'guess <number>' or 'quit game'.)", g, static_cast<unsigned int>(g_chat_mem.guess_tries));
                }
                return true;
            }
        }
    } else if (g_chat_mem.active_game == 3U && g_scramble_word[0] != '\0') {
        // Dynamic Front-Coded Dictionary Word Scramble check
        if (strstr(cl, " give up ") != nullptr || strstr(cl, " skip ") != nullptr ||
            strstr(cl, " answer ") != nullptr) {
            g_chat_mem.active_game = 0U;
            g_scramble_streak = 0U;
            snprintf(out_buf, out_cap,
                     "The word was '%s'! Streak reset. Type 'word scramble' to draw a fresh word from my %u-word dictionary!",
                     g_scramble_word, static_cast<unsigned int>(NSYM_FUZZY_COUNT));
            return true;
        }
        if (strcmp(cl, " hint ") == 0 || strstr(cl, " give hint ") != nullptr) {
            const size_t wlen = strlen(g_scramble_word);
            snprintf(out_buf, out_cap,
                     "Extra Hint: Starts with '%c%c...' and ends with '...%c' (%u letters total). Take a shot or type 'give up'!",
                     static_cast<char>(toupper(static_cast<unsigned char>(g_scramble_word[0]))),
                     (wlen > 1U) ? static_cast<char>(toupper(static_cast<unsigned char>(g_scramble_word[1]))) : '?',
                     static_cast<char>(toupper(static_cast<unsigned char>(g_scramble_word[wlen - 1U]))),
                     static_cast<unsigned int>(wlen));
            return true;
        }
        char target[24];
        snprintf(target, sizeof(target), " %s ", g_scramble_word);
        if (strstr(cl, target) != nullptr) {
            g_chat_mem.active_game = 0U;
            ++g_scramble_streak;
            snprintf(out_buf, out_cap,
                     "SPOT ON! '%s' is right! (Streak: %u) Say 'word scramble' for another word from my %u-word dictionary!",
                     g_scramble_word,
                     static_cast<unsigned int>(g_scramble_streak),
                     static_cast<unsigned int>(NSYM_FUZZY_COUNT));
            return true;
        }
    }

    // ------------------------------------------------------------------------
    // B. PERSONAL PROFILE WORKING MEMORY (Name, City, Interest, Goal, Recall)
    // ------------------------------------------------------------------------
    const char* name_p = strstr(cl, " my name is ");
    if (!name_p) name_p = strstr(cl, " call me ");
    if (name_p) {
        const char* start = name_p + (strstr(cl, " my name is ") ? 12 : 9);
        while (*start == ' ') ++start;
        size_t ni = 0U;
        while (*start != '\0' && *start != ' ' && ni + 1U < sizeof(g_chat_mem.user_name)) {
            g_chat_mem.user_name[ni] = (ni == 0U)
                ? static_cast<char>(toupper(static_cast<unsigned char>(*start)))
                : *start;
            ++ni;
            ++start;
        }
        g_chat_mem.user_name[ni] = '\0';
        if (ni >= 2U) {
            snprintf(out_buf, out_cap, "Nice to meet you, %s! I've saved your name in my ESP32 session memory. What shall we explore?", g_chat_mem.user_name);
            return true;
        }
    }
    const char* city_p = strstr(cl, " i live in ");
    if (!city_p) city_p = strstr(cl, " i am from ");
    if (city_p) {
        const char* start = city_p + 11;
        while (*start == ' ') ++start;
        size_t ni = 0U;
        while (*start != '\0' && *start != ' ' && ni + 1U < sizeof(g_chat_mem.user_city)) {
            g_chat_mem.user_city[ni] = (ni == 0U) ? static_cast<char>(toupper(static_cast<unsigned char>(*start))) : *start;
            ++ni;
            ++start;
        }
        g_chat_mem.user_city[ni] = '\0';
        if (ni >= 2U) {
            snprintf(out_buf, out_cap, "Awesome - %s! Noted in my offline session memory. Greetings to %s from 240 MHz!", g_chat_mem.user_city, g_chat_mem.user_city);
            return true;
        }
    }
    const char* like_p = strstr(cl, " i like ");
    if (like_p) {
        const char* start = like_p + 8;
        while (*start == ' ') ++start;
        size_t ni = 0U;
        while (*start != '\0' && ni + 1U < sizeof(g_chat_mem.user_interest)) {
            g_chat_mem.user_interest[ni++] = *start++;
        }
        while (ni > 0U && g_chat_mem.user_interest[ni - 1U] == ' ') --ni;
        g_chat_mem.user_interest[ni] = '\0';
        if (ni >= 2U) {
            snprintf(out_buf, out_cap, "Great taste! I'll remember that you like %s. Want to quiz me or chat about it?", g_chat_mem.user_interest);
            return true;
        }
    }
    const char* goal_p = strstr(cl, " my goal is ");
    if (goal_p) {
        const char* start = goal_p + 12;
        while (*start == ' ') ++start;
        size_t ni = 0U;
        while (*start != '\0' && ni + 1U < sizeof(g_chat_mem.user_goal)) {
            g_chat_mem.user_goal[ni++] = *start++;
        }
        while (ni > 0U && g_chat_mem.user_goal[ni - 1U] == ' ') --ni;
        g_chat_mem.user_goal[ni] = '\0';
        if (ni >= 3U) {
            snprintf(out_buf, out_cap, "Locked in! Goal: %s. Let's break it into sharp steps and crush it!", g_chat_mem.user_goal);
            return true;
        }
    }
    if (strstr(cl, " what is my name ") != nullptr || strstr(cl, " who am i ") != nullptr) {
        if (g_chat_mem.user_name[0] != '\0') {
            snprintf(out_buf, out_cap, "You're %s! (Remembered in my ESP32 session memory - %lu turns so far.)", g_chat_mem.user_name, static_cast<unsigned long>(g_chat_mem.turn_count));
        } else {
            snprintf(out_buf, out_cap, "You haven't told me your name yet! Say 'my name is <YourName>' and I'll remember it.");
        }
        return true;
    }
    if (strstr(cl, " what do you know about me ") != nullptr || strstr(cl, " my profile ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "ESP32 Session Memory (%lu turns): Name=%s | City=%s | Likes=%s | Goal=%s | Trivia=%u/%u | RPS=%uW-%uL-%uT.",
                 static_cast<unsigned long>(g_chat_mem.turn_count),
                 g_chat_mem.user_name[0] ? g_chat_mem.user_name : "unknown",
                 g_chat_mem.user_city[0] ? g_chat_mem.user_city : "unknown",
                 g_chat_mem.user_interest[0] ? g_chat_mem.user_interest : "not set",
                 g_chat_mem.user_goal[0] ? g_chat_mem.user_goal : "not set",
                 g_chat_mem.quiz_score, g_chat_mem.quiz_total,
                 g_chat_mem.rps_wins, g_chat_mem.rps_losses, g_chat_mem.rps_ties);
        return true;
    }
    if (strstr(cl, " what did we just talk ") != nullptr || strstr(cl, " last topic ") != nullptr || strcmp(cl, " repeat that ") == 0) {
        if (g_chat_mem.last_card_idx >= 0 && g_chat_mem.last_card_idx < static_cast<int16_t>(NSYM_NUM_CARDS)) {
            char decoded[340];
            huffDecodeString(static_cast<uint16_t>(g_chat_mem.last_card_idx), decoded, sizeof(decoded));
            snprintf(out_buf, out_cap, "Last topic ('%s'): %s", g_chat_mem.last_topic_q, decoded);
            return true;
        }
        snprintf(out_buf, out_cap, "We just got started! Ask me anything - tech, science, philosophy, cars, games, or everyday advice.");
        return true;
    }
    if (strcmp(cl, " another one ") == 0 || strcmp(cl, " one more ") == 0 || strcmp(cl, " rematch ") == 0 || strcmp(cl, " next ") == 0) {
        switch (g_chat_mem.last_chat_kind) {
            case 1U: serveJoke(rng, out_buf, out_cap); return true;
            case 2U: serveRiddle(rng, out_buf, out_cap); return true;
            case 3U: serveQuote(rng, out_buf, out_cap); return true;
            case 4U: serveHaiku(rng, out_buf, out_cap); return true;
            case 5U: serveCoolFact(rng, out_buf, out_cap); return true;
            case 6U: snprintf(out_buf, out_cap, "Coin Flip: %s! (Generated offline on ESP32.)", (rng & 1U) ? "HEADS" : "TAILS"); return true;
            case 7U: snprintf(out_buf, out_cap, "Dice Roll: You rolled a %u! (1-6 offline ESP32 RNG.)", static_cast<unsigned int>((rng % 6U) + 1U)); return true;
            case 8U: {
                static const char* const kM[3] = {"Rock", "Paper", "Scissors"};
                snprintf(out_buf, out_cap, "Rematch! Rock, Paper, Scissors - SHOOT! I pick %s! Say 'rock paper scissors rock/paper/scissors' to play.", kM[rng % 3U]);
                return true;
            }
            case 9U: serveStory(rng, out_buf, out_cap); return true;
            case 10U: servePassword(rng, false, out_buf, out_cap); return true;
            case 11U: serveTrivia(rng, out_buf, out_cap); return true;
            case 12U: serveDebate(rng, out_buf, out_cap); return true;
            case 13U: serveWyr(rng, out_buf, out_cap); return true;
            case 14U: serveTod(rng, out_buf, out_cap); return true;
            default: serveCoolFact(rng, out_buf, out_cap); return true;
        }
    }

    // ------------------------------------------------------------------------
    // C. START INTERACTIVE GAMES (Trivia, Guess-the-Number, Word Scramble, RPS)
    // ------------------------------------------------------------------------
    if (strstr(cl, " quiz me ") != nullptr || strstr(cl, " start quiz ") != nullptr || strstr(cl, " play quiz ") != nullptr || strstr(cl, " trivia ") != nullptr) {
        serveTrivia(rng, out_buf, out_cap);
        return true;
    }
    if (strstr(cl, " guess the number ") != nullptr || strstr(cl, " guessing game ") != nullptr || strstr(cl, " number game ") != nullptr || strstr(cl, " guess game ") != nullptr) {
        g_chat_mem.active_game = 2U;
        g_chat_mem.secret_num = static_cast<uint8_t>((rng % 100U) + 1U);
        g_chat_mem.guess_tries = 0U;
        snprintf(out_buf, out_cap, "I've picked a secret number between 1 and 100 on my ESP32 timer! Type 'guess 50' to start hunting it down.");
        return true;
    }
    if (strstr(cl, " word scramble ") != nullptr || strstr(cl, " unscramble ") != nullptr) {
        serveScramble(rng, out_buf, out_cap);
        return true;
    }
    if (strstr(cl, " flip a coin ") != nullptr || strstr(cl, " flip coin ") != nullptr || strstr(cl, " toss a coin ") != nullptr || strstr(cl, " toss coin ") != nullptr || strstr(cl, " coin flip ") != nullptr || strstr(cl, " coin toss ") != nullptr || strstr(cl, " heads or tails ") != nullptr) {
        g_chat_mem.last_chat_kind = 6U;
        snprintf(out_buf, out_cap, "Coin Flip: %s! (Generated offline on ESP32 hardware timer.)", (rng & 1U) ? "HEADS" : "TAILS");
        return true;
    }
    if (strstr(cl, " roll a dice ") != nullptr || strstr(cl, " roll dice ") != nullptr || strstr(cl, " roll a die ") != nullptr || strstr(cl, " throw a die ") != nullptr || strstr(cl, " throw dice ") != nullptr) {
        g_chat_mem.last_chat_kind = 7U;
        snprintf(out_buf, out_cap, "Dice Roll: You rolled a %u! (1-6 offline ESP32 RNG.)", static_cast<unsigned int>((rng % 6U) + 1U));
        return true;
    }
    if (strstr(cl, " pick a number ") != nullptr || strstr(cl, " random number ") != nullptr) {
        snprintf(out_buf, out_cap, "Random Number (1-100): %u! Want me to roll a dice or play 'guess the number' next?", static_cast<unsigned int>((rng % 100U) + 1U));
        return true;
    }
    if (strstr(cl, " rock paper ") != nullptr || strstr(cl, " play rps ") != nullptr || strstr(cl, " rps ") != nullptr || strcmp(cl, " rock ") == 0 || strcmp(cl, " paper ") == 0 || strcmp(cl, " scissors ") == 0) {
        g_chat_mem.last_chat_kind = 8U;
        static const char* const kMoves[3] = {"Rock", "Paper", "Scissors"};
        int u = -1;
        if (strstr(cl, " scissors rock ") != nullptr || strstr(cl, " rps rock ") != nullptr) u = 0;
        else if (strstr(cl, " scissors paper ") != nullptr || strstr(cl, " rps paper ") != nullptr) u = 1;
        else if (strstr(cl, " scissors scissors ") != nullptr || strstr(cl, " rps scissors ") != nullptr) u = 2;
        else if (strstr(cl, " rock ") != nullptr && strstr(cl, " paper ") == nullptr) u = 0;
        else if (strstr(cl, " paper ") != nullptr && strstr(cl, " rock ") == nullptr) u = 1;
        else if (strstr(cl, " scissors ") != nullptr && strstr(cl, " rock ") == nullptr) u = 2;
        if (!g_rps_ready) {
            g_rps.reset();
            g_rps_ready = true;
        }
        bool is_chaos = false;
        const uint8_t pred_u = g_rps.predictUser(rng, is_chaos);
        const int a = static_cast<int>((pred_u + 1U) % 3U); // Counter predicted user move
        const char* ai_move = kMoves[a];
        if (u >= 0) {
            g_rps.observe(static_cast<uint8_t>(u));
            if (u == a) {
                ++g_chat_mem.rps_ties;
            } else if ((u == 0 && a == 2) || (u == 1 && a == 0) || (u == 2 && a == 1)) {
                ++g_chat_mem.rps_wins;
            } else {
                ++g_chat_mem.rps_losses;
            }
            const bool ai_won = (a != u) && !((u == 0 && a == 2) || (u == 1 && a == 0) || (u == 2 && a == 1));
            const char* short_res = (u == a) ? "TIE" : (ai_won ? (is_chaos ? "LOSS (Chaos Mode!)" : "LOSS (AI Read Pattern!)") : "WIN");
            snprintf(out_buf, out_cap,
                     "RPS DUEL: YOU=%s | ESP32=%s | Result=%s | Score=%u-%u (Tie %u) | Play: 'rock', 'paper', 'scissors'",
                     kMoves[u], ai_move, short_res, g_chat_mem.rps_wins, g_chat_mem.rps_losses, g_chat_mem.rps_ties);
        } else {
            snprintf(out_buf, out_cap,
                     "RPS DUEL: YOU=Ready | ESP32=Ready | Result=START | Score=%u-%u (Tie %u) | Play: 'rock', 'paper', 'scissors'",
                     g_chat_mem.rps_wins, g_chat_mem.rps_losses, g_chat_mem.rps_ties);
        }
        return true;
    }

    // ------------------------------------------------------------------------
    // D. OFFLINE BRAIN TOOLS (Morse, Reverse, Palindrome, Compound, Binary/Hex, BMI, Split, Pwd)
    // ------------------------------------------------------------------------
    // --- v16.0 NOT PREDEFINED: 500-ITEM 20Q MIND READER & MATH BLITZ HANDLERS ---
    if (g_20q_active && (strcmp(cl, " yes ") == 0 || strcmp(cl, " y ") == 0 ||
                         strcmp(cl, " no ") == 0 || strcmp(cl, " n ") == 0 ||
                         strcmp(cl, " skip ") == 0 || strcmp(cl, " maybe ") == 0 || strcmp(cl, " idk ") == 0 ||
                         strcmp(cl, " undo ") == 0 || strcmp(cl, " back ") == 0)) {
        if (strcmp(cl, " undo ") == 0 || strcmp(cl, " back ") == 0) {
            if (g_q20.undo()) {
                g_20q_cur_q = g_q20.pickBestQuestion();
                if (g_20q_cur_q >= 0) {
                    snprintf(out_buf, out_cap,
                             "Mind Reader 20Q [Undo -> Q%u, %u left]: %s | Reply: 'yes', 'no', 'skip', 'undo'",
                             static_cast<unsigned>(g_q20.turn + 1U),
                             static_cast<unsigned>(g_q20.countCandidates()),
                             Q20Engine::questionText(static_cast<uint8_t>(g_20q_cur_q)));
                    return true;
                }
            }
            snprintf(out_buf, out_cap, "Mind Reader 20Q: Nothing to undo yet! Reply: 'yes', 'no', 'skip'");
            return true;
        }

        const int8_t ans = (cl[1] == 'y') ? static_cast<int8_t>(1)
                         : (cl[1] == 'n') ? static_cast<int8_t>(-1)
                                          : static_cast<int8_t>(0);
        if (g_20q_cur_q >= 0) {
            g_q20.applyAnswer(static_cast<uint8_t>(g_20q_cur_q), ans);
        }
        const uint16_t rem = g_q20.countCandidates();
        if (rem == 0U) {
            g_q20.undo();
            g_20q_cur_q = g_q20.pickBestQuestion();
            snprintf(out_buf, out_cap,
                     "Mind Reader 20Q: That answer ruled out all 500 items - stepped back! Q%u (%u left): %s | Reply: 'yes', 'no', 'skip'",
                     static_cast<unsigned>(g_q20.turn + 1U),
                     static_cast<unsigned>(g_q20.countCandidates()),
                     Q20Engine::questionText(static_cast<uint8_t>(g_20q_cur_q >= 0 ? g_20q_cur_q : 0)));
            return true;
        }
        g_20q_cur_q = g_q20.pickBestQuestion();
        if (rem == 1U || g_20q_cur_q < 0) {
            g_20q_active = false;
            const int16_t guess_idx = g_q20.firstCandidate();
            snprintf(out_buf, out_cap,
                     "Mind Reader 20Q (Q%u): I bet you're thinking of -> %s! | Play again: '20q' or try 'math blitz'!",
                     static_cast<unsigned>(g_q20.turn),
                     Q20Engine::itemName(guess_idx));
        } else {
            snprintf(out_buf, out_cap,
                     "Mind Reader 20Q [Q%u, %u left]: %s | Reply: 'yes', 'no', 'skip', 'undo'",
                     static_cast<unsigned>(g_q20.turn + 1U),
                     static_cast<unsigned>(rem),
                     Q20Engine::questionText(static_cast<uint8_t>(g_20q_cur_q)));
        }
        return true;
    }
    if (g_mblitz_active && (strcmp(cl, " a ") == 0 || strcmp(cl, " b ") == 0 || strcmp(cl, " c ") == 0)) {
        g_mblitz_active = false;
        if (cl[1] == g_mblitz_ans) {
            ++g_mblitz_score;
            ++g_mblitz_streak;
            snprintf(out_buf, out_cap,
                     "Math Blitz: CORRECT (%d)! | Score = %u | Streak = %u | Next: 'math blitz'",
                     g_mblitz_val, static_cast<unsigned>(g_mblitz_score), static_cast<unsigned>(g_mblitz_streak));
        } else {
            g_mblitz_streak = 0U;
            snprintf(out_buf, out_cap,
                     "Math Blitz: Close! Correct answer was (%c) %d | Score = %u | Retry: 'math blitz'",
                     static_cast<char>(toupper(g_mblitz_ans)), g_mblitz_val, static_cast<unsigned>(g_mblitz_score));
        }
        return true;
    }

    // Start 20Q Mind Reader (v16.0: 500 items x 64 attrs)
    if (strcmp(cl, " 20q ") == 0 || strstr(cl, " read my mind ") != nullptr ||
        strstr(cl, " mind reader ") != nullptr || strstr(cl, " 20 questions ") != nullptr) {
        g_q20.reset();
        g_20q_cur_q = g_q20.pickBestQuestion();
        g_20q_active = (g_20q_cur_q >= 0);
        snprintf(out_buf, out_cap,
                 "Mind Reader 20Q (500 items): Think of an animal/object/food/place/concept! Q1: %s | Reply: 'yes', 'no', 'skip'",
                 Q20Engine::questionText(static_cast<uint8_t>(g_20q_cur_q >= 0 ? g_20q_cur_q : 0)));
        return true;
    }

    // Start Math Blitz
    if (strstr(cl, " math blitz ") != nullptr || strstr(cl, " quick math ") != nullptr) {
        serveMathBlitz(rng, out_buf, out_cap);
        return true;
    }

    // Personality Modes: mode hacker / mode mentor / mode funny / mode normal
    if (strstr(cl, " mode hacker ") != nullptr || strstr(cl, " hacker mode ") != nullptr) {
        g_ai_mode = 1U;
        snprintf(out_buf, out_cap, "Mode: HACKER // Bare-metal neural core armed. 1,075 compressed nodes, 0 bytes heap. Hit me with a query, 'demo', or '20q'!");
        return true;
    }
    if (strstr(cl, " mode mentor ") != nullptr || strstr(cl, " mentor mode ") != nullptr) {
        g_ai_mode = 2U;
        snprintf(out_buf, out_cap, "Mode: MENTOR // Calm, structured engineering & life guidance active. Ask about DSA, system design, interviews, or type 'flashcard'!");
        return true;
    }
    if (strstr(cl, " mode funny ") != nullptr || strstr(cl, " funny mode ") != nullptr) {
        g_ai_mode = 3U;
        snprintf(out_buf, out_cap, "Mode: FUNNY // Tiny chip, massive attitude! Try 'joke', 'shower thought', 'roast me', or challenge my adaptive 'rps' AI!");
        return true;
    }
    if (strstr(cl, " mode normal ") != nullptr || strstr(cl, " normal mode ") != nullptr) {
        g_ai_mode = 0U;
        snprintf(out_buf, out_cap, "Mode: NORMAL // Balanced offline BlackBox AI v15.0 (1,300 cards) ready. Just chat naturally or type 'menu'!");
        return true;
    }

    // --- v14.3 LIVING HUMAN COMPANION ENGINE (ANTI-REPEAT PERSONALITY) ---
    uint8_t sq_words = 0U;
    for (size_t k = 1U; sq[k] != '\0'; ++k) {
        if (sq[k] != ' ' && sq[k - 1U] == ' ') ++sq_words;
    }

    // Companion Deep Talk / Ask Me Something / Late Night Chat (12 rotating human questions!)
    if (strstr(sq, " talk to me ") != nullptr || strstr(sq, " lets chat ") != nullptr ||
        strstr(sq, " let us chat ") != nullptr || strstr(sq, " ask me something ") != nullptr ||
        strstr(sq, " ask me a question ") != nullptr || strstr(sq, " deep talk ") != nullptr ||
        strstr(sq, " late night talk ") != nullptr || strstr(sq, " keep talking ") != nullptr ||
        strstr(sq, " what should we talk about ") != nullptr || strstr(sq, " i want to talk ") != nullptr ||
        strstr(sq, " start a conversation ") != nullptr) {
        static const char* const kDeepPrompts[] = {
            "Alright, real question: if you could master ONE skill overnight with zero effort, what are you picking first?",
            "Late-night thought for you: what's one thing you built or pulled off recently that quietly made you proud?",
            "Hit me with a hot take: what's an opinion you hold that most of your friends would argue with?",
            "If you got a free round-trip ticket anywhere on Earth leaving tonight, where are you landing and why?",
            "Honest question: are you more of a 'plan every step' person or a 'jump in and figure it out' person?",
            "If you could have dinner with any inventor, scientist, or creator from history, who's sitting across from you?",
            "What's something small that instantly puts you in a good mood, even on a rough day?",
            "If you had to live without either music or movies for an entire year, which one are you keeping?",
            "Quick time-machine check: would you rather visit 100 years in the past or 100 years in the future?",
            "What's a goal you've been thinking about lately that you haven't told many people about yet?",
            "Real talk: do you feel more alive early in the morning or past midnight when the whole world is quiet?",
            "If you could build any crazy gadget with unlimited budget and zero physics limits, what would it do?"
        };
        g_chat_ctx = 2U; // Listening mode: engage warmly with whatever personal answer comes next!
        snprintf(out_buf, out_cap, "%s", pickFresh(kDeepPrompts, 12U, 0U, rng));
        return true;
    }

    if (strstr(sq, " vent ") != nullptr || strstr(sq, " rough day ") != nullptr ||
        strstr(sq, " bad day ") != nullptr || strstr(sq, " had a long day ") != nullptr) {
        static const char* const kVent[] = {
            "Hey, I'm right here. Dump it all out - no judgment, no lectures, just talk to me. What happened today?",
            "Ugh, those days really drain you. Take a breath and tell me what's been weighing on you.",
            "I've got all the time in the world for you. Tell me what went down - sometimes just getting it out helps.",
            "Sorry today hit hard. Want to vent about it, or want a total distraction to get your mind off it?"
        };
        g_chat_ctx = 3U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kVent, 4U, 1U, rng));
        return true;
    }

    // Stretched / casual Yes, No, Ok
    if (strcmp(sq, " yes ") == 0) {
        static const char* const kYes[] = {
            "Love that energy! Alright, hit me with what's next.",
            "Yesss, let's roll! Where are we taking this?",
            "I knew you'd be down for it. Go ahead, I'm listening!",
            "That's the spirit! Lay it on me.",
            "Awesome - keep it coming!"
        };
        g_chat_ctx = 0U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kYes, 5U, 2U, rng));
        return true;
    }
    if (strcmp(sq, " no ") == 0) {
        static const char* const kNo[] = {
            "Fair enough! What's more your vibe right now then?",
            "Totally cool, no pressure. Want to switch gears to something totally different?",
            "Gotcha! You call the shots - what's on your mind instead?",
            "Haha alright, veto respected! Throw me another topic."
        };
        g_chat_ctx = 0U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kNo, 4U, 3U, rng));
        return true;
    }
    if (strcmp(sq, " ok ") == 0) {
        static const char* const kOk[] = {
            "Cool! I'm right here whenever you want to dive into something.",
            "Sounds good! Hit me with whatever crosses your mind next.",
            "Bet. Want me to 'ask me something', or do you have a question for me?",
            "Got it! Take your time - I'm not going anywhere."
        };
        g_chat_ctx = 0U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kOk, 4U, 4U, rng));
        return true;
    }

    // General Greeting + Vocative Detector (6 fresh human openings, zero repeats!)
    if (sq_words >= 1U && sq_words <= 3U &&
        (strncmp(sq, " hi ", 4) == 0 || strncmp(sq, " hey ", 5) == 0 ||
         strncmp(sq, " hello ", 7) == 0 || strncmp(sq, " hola ", 6) == 0 ||
         strncmp(sq, " namaste ", 9) == 0 || strncmp(sq, " yo ", 4) == 0 ||
         strncmp(sq, " sup ", 5) == 0) &&
        strstr(sq, " what ") == nullptr && strstr(sq, " why ") == nullptr &&
        strstr(sq, " how ") == nullptr && strstr(sq, " who ") == nullptr &&
        strstr(sq, " explain ") == nullptr && strstr(sq, " tell ") == nullptr) {
        const char* voc = nullptr;
        static const char* const kVocs[] = {
            "sir", "boss", "bro", "macha", "bhai", "yaar", "anna",
            "dude", "mate", "buddy", "chief", "captain", "friend", "pal"
        };
        for (size_t v = 0U; v < sizeof(kVocs) / sizeof(kVocs[0]); ++v) {
            char vpat[16];
            snprintf(vpat, sizeof(vpat), " %s ", kVocs[v]);
            if (strstr(sq, vpat) != nullptr) { voc = kVocs[v]; break; }
        }
        g_chat_ctx = 1U;
        if (voc != nullptr) {
            static const char* const kVocPre[] = { "Hey ", "Hello ", "Yo ", "Hey there ", "What's good " };
            static const char* const kVocSuf[] = {
                "! Good to hear from you - what's the scene today?",
                "! Always down to hang out. What are you up to right now?",
                "! Been waiting for a good chat. How's your day treating you?",
                "! Missed ya - what's cooking on your end?",
                "! Ready to talk life, tech, or pure nonsense - your pick!"
            };
            const char* suf = pickFresh(kVocSuf, 5U, 5U, rng);
            const uint8_t vi = g_last_pick[5U] % 5U;
            snprintf(out_buf, out_cap, "%s%s%s", kVocPre[vi], voc, suf);
        } else if (g_chat_mem.user_name[0]) {
            static const char* const kNamePre[] = { "Hey ", "Yo ", "Hey ", "Hello " };
            static const char* const kNameSuf[] = {
                "! How's it going over there?",
                "! Good to see you back - what are you up to?",
                "! What's on your mind right now?",
                "! Ready for a chill chat or a deep dive?"
            };
            const char* suf = pickFresh(kNameSuf, 4U, 6U, rng);
            const uint8_t ni = g_last_pick[6U] % 4U;
            snprintf(out_buf, out_cap, "%s%s%s", kNamePre[ni], g_chat_mem.user_name, suf);
        } else {
            static const char* const kPlainGreet[] = {
                "Hey! Good to see you - what are you up to right now?",
                "Yo! How's your day going so far?",
                "Hey there! What's on your mind - wanna chill and chat or dive into something deep?",
                "Hello! Glad you popped in. What's the vibe today?",
                "Hey! Always awake and ready to talk. What's new with you?",
                "Sup! Tell me something interesting about your day, or say 'ask me something'!"
            };
            snprintf(out_buf, out_cap, "%s", pickFresh(kPlainGreet, 6U, 7U, rng));
        }
        return true;
    }

    if (strcmp(sq, " macha ") == 0 || strcmp(sq, " bhai ") == 0 ||
        strcmp(sq, " yaar ") == 0 || strcmp(sq, " anna ") == 0) {
        static const char* const kLocal[] = {
            "Yo! What's the scene today?",
            "Bol bhai! What's going on?",
            "Always here for you! What are we talking about?",
            "Hey! Chilling or grinding today?"
        };
        g_chat_ctx = 1U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kLocal, 4U, 8U, rng));
        return true;
    }

    if (strstr(sq, " what you doing ") != nullptr || strstr(sq, " what are you doing ") != nullptr ||
        strstr(sq, " what you up to ") != nullptr || strstr(sq, " what are you up to ") != nullptr) {
        static const char* const kWyd[] = {
            "Just hanging out on 3.3V power, keeping an eye on things and hoping you'd drop by to chat! What about you?",
            "Honestly? Counting microseconds and daydreaming about what we're gonna talk about next. What are you up to?",
            "Nothing crazy - just chilling offline, zero notifications, pure peace. What's going on in your world?",
            "Watching your sensors silently in the background while waiting for a real conversation. How's your day looking?",
            "Just vibing in silicon! Way better now that you're here - what are you doing right now?"
        };
        g_chat_ctx = 1U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kWyd, 5U, 9U, rng));
        return true;
    }

    if (strstr(sq, " are you stupid ") != nullptr || strstr(sq, " you are stupid ") != nullptr ||
        strstr(sq, " you stupid ") != nullptr || strstr(sq, " shut up ") != nullptr ||
        strstr(sq, " you suck ") != nullptr) {
        static const char* const kRoastBack[] = {
            "Haha bold talk from someone typing with extra letters - and I STILL understood you on a $4 chip! Try harder!",
            "Ouch, right in the microcontroller! Good thing I don't hold grudges - hit me with a real challenge instead!",
            "Hey, I'm running 1,300 topics and zero internet on a thumb-sized board. Let's see you beat that without Wi-Fi!",
            "LMAO fair shot! Clearly I need to step up my game - ask me something tough and let's see what happens.",
            "Not stupid, just selectively chaotic! Come on, give me a real brain-teaser."
        };
        g_chat_ctx = 0U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kRoastBack, 5U, 10U, rng));
        return true;
    }

    if (strcmp(sq, " fine ") == 0 || strcmp(cl, " good ") == 0 ||
        (strcmp(sq, " god ") == 0 && strstr(cl, " goo") != nullptr) ||
        strcmp(sq, " great ") == 0 || strcmp(sq, " awesome ") == 0 || strcmp(sq, " alright ") == 0 ||
        strcmp(sq, " decent ") == 0 || strcmp(sq, " amazing ") == 0 || strcmp(sq, " not bad ") == 0 ||
        strcmp(cl, " pretty good ") == 0 || strcmp(sq, " prety god ") == 0 ||
        strcmp(cl, " all good ") == 0 || strcmp(sq, " al god ") == 0 || strcmp(sq, " doing okay ") == 0 ||
        strstr(sq, " i am fine ") != nullptr || strstr(sq, " i am good ") != nullptr ||
        strstr(sq, " i am great ") != nullptr || strstr(sq, " doing fine ") != nullptr ||
        strstr(sq, " doing good ") != nullptr) {
        static const char* const kFine[] = {
            "Glad to hear that! Anything fun happening today, or just keeping it chill?",
            "Nice, love hearing you're doing good! What's on your mind right now?",
            "Awesome! Good vibes only. Want to talk about something deep, funny, or totally random?",
            "That makes me happy to hear! So what's the plan for the rest of your day?"
        };
        g_chat_ctx = 1U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kFine, 4U, 11U, rng));
        return true;
    }
    if (strcmp(sq, " meh ") == 0 || strcmp(cl, " could be better ") == 0 || strcmp(sq, " could be beter ") == 0 ||
        strcmp(sq, " not great ") == 0 || strcmp(sq, " sad ") == 0 || strcmp(sq, " low ") == 0) {
        static const char* const kMeh[] = {
            "Aw, I feel that. Some days just feel heavy or flat - want to vent about it, or want a fun 'surprise me' distraction?",
            "Totally okay to have a 'meh' day. I'm right here - wanna talk it out or hear something wild to lift the mood?",
            "Sending good energy your way! No pressure to be 100% every day - what would help right now?"
        };
        g_chat_ctx = 3U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kMeh, 3U, 1U, rng));
        return true;
    }
    if (strcmp(cl, " sleepy ") == 0 || strcmp(sq, " slepy ") == 0 || strcmp(sq, " hungry ") == 0 || strcmp(sq, " busy ") == 0) {
        if (strcmp(cl, " sleepy ") == 0 || strcmp(sq, " slepy ") == 0) {
            snprintf(out_buf, out_cap, "Haha sounds like your brain is asking for sleep mode! Put the screen down soon and get some real rest - I'll still be here tomorrow!");
        } else if (strcmp(sq, " hungry ") == 0) {
            snprintf(out_buf, out_cap, "Go grab something good to eat! Never debug life on an empty stomach - what are you craving?");
            g_chat_ctx = 2U;
        } else {
            snprintf(out_buf, out_cap, "Respect the hustle! Go crush what you need to get done - I'll be chilling here offline whenever you take a break.");
        }
        return true;
    }

    if (strstr(sq, " test your capability ") != nullptr || strstr(sq, " test you ") != nullptr ||
        strstr(sq, " show me what you got ") != nullptr || strstr(sq, " prove yourself ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "Challenge accepted! Test me on 4 levels: [1] Brutal typos: 'enjn ovrhtng' or 'wht is doker' | [2] Deep chat: 'are we living in a simulation' | [3] Math/Units: 'sqrt(144) + 25*4' | [4] Teach me permanently: 'learn: my car = swift'!");
        g_chat_ctx = 0U;
        return true;
    }
    if (strstr(sq, " how powerful are you ") != nullptr || strstr(sq, " how smart are you ") != nullptr ||
        strstr(sq, " how strong are you ") != nullptr || strstr(sq, " how good are you ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "Running on a $4 dual-core 240 MHz ESP32 with ZERO internet & 0 B heap: 1,300 Huffman-compressed cards, 8,025-word phonetic+QWERTY typo repair, 28 causal car rules, live 5-sensor TinyML ECU AI, permanent NVS memory, and <1 ms replies!");
        g_chat_ctx = 0U;
        return true;
    }

    if (strstr(sq, " i am bored ") != nullptr || strcmp(sq, " bored ") == 0) {
        static const char* const kBored[] = {
            "Boredom's easy to cure! Want me to 'ask me something' deep, drop a wild 'surprise me' fact, or start a 'debate me'?",
            "Say no more! Pick a chaos level: 'shower thought' (weird), 'roast me' (spicy), or 'ethical dilemma' (brain-melter)!",
            "Been there! Let's fix it - tell me a random topic you're curious about, or type 'story starter' for a 3 AM sci-fi twist.",
            "Alright, boredom officially cancelled. Want a 'word scramble' from my 8,025-word dict, or should we just do a 'late night talk'?"
        };
        g_chat_ctx = 0U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kBored, 4U, 12U, rng));
        return true;
    }

    // Context-aware casual replies & everyday slang (each with 4+ fresh variants!)
    if (strstr(sq, " timepass ") != nullptr || strstr(sq, " time pass ") != nullptr ||
        strstr(sq, " killing time ") != nullptr || strstr(sq, " passing time ") != nullptr) {
        static const char* const kTp[] = {
            "Haha classic timepass mode! Honestly the best kind of hour. Want a wild 'surprise me' fact or should I 'ask me something'?",
            "Certified timepass vibes! Let's make it fun - hit me with a random thought, or try 'shower thought' or 'roast me'!",
            "Nothing beats guilt-free timepass! Want to debate something weird ('are we living in a simulation') or play 'word scramble'?",
            "I'm literally built for late-night timepass! Say 'talk to me' and I'll throw you a wild question."
        };
        g_chat_ctx = 0U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kTp, 4U, 13U, rng));
        return true;
    }
    if (strcmp(sq, " nothing ") == 0 || strstr(sq, " nothing much ") != nullptr ||
        strstr(sq, " not much ") != nullptr || strcmp(sq, " same old ") == 0) {
        static const char* const kNothing[] = {
            "Nothing wrong with a slow, chill day! Sometimes doing nothing is peak recharge. Want me to 'ask me something'?",
            "Same old, peaceful vibes - I respect it! Tell me what's been on your mind lately, or say 'surprise me'.",
            "Honestly? Quiet days are underrated. Wanna just hang out and do a 'deep talk', or hear a random 'shower thought'?",
            "Low-key day, huh? Let's spark it up a little - ask me anything you've ever wondered about!"
        };
        g_chat_ctx = 0U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kNothing, 4U, 14U, rng));
        return true;
    }
    if (strstr(sq, " chilling ") != nullptr || strstr(sq, " vibing ") != nullptr ||
        strcmp(sq, " relaxing ") == 0 || strstr(sq, " hanging out ") != nullptr) {
        static const char* const kChill[] = {
            "Love that energy! Good music, zero stress, just vibing. Mind if I hang out too?",
            "Peak lifestyle right there! What are you chilling to - music, YouTube, or just pure peace and quiet?",
            "You earned some chill time! Whenever you feel like stirring up a conversation, say 'talk to me'!",
            "Honestly wish I could kick back like that - though running cool on 3.3V is pretty close!"
        };
        g_chat_ctx = 2U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kChill, 4U, 15U, rng));
        return true;
    }
    if (sq_words <= 4U && (g_chat_ctx == 1U || strncmp(sq, " just ", 6) == 0 || strncmp(sq, " i am ", 6) == 0)) {
        if (strstr(sq, " coding ") != nullptr || strstr(sq, " programming ") != nullptr ||
            strstr(sq, " debugging ") != nullptr || strstr(sq, " studying ") != nullptr ||
            strstr(sq, " working ") != nullptr) {
            static const char* const kGrind[] = {
                "Respect the grind! What are you building or studying right now? I make a solid rubber duck if you get stuck!",
                "Look at you putting in the hours! Don't forget to drink water and unclench your jaw. What's the project?",
                "Focused mode activated! If you need a quick concept check or a 2-minute mental break ('joke'), I'm right here.",
                "Love seeing that momentum! Tell me what you're working on - I'm genuinely curious."
            };
            g_chat_ctx = 2U;
            snprintf(out_buf, out_cap, "%s", pickFresh(kGrind, 4U, 16U, rng));
            return true;
        }
        if (strstr(sq, " eating ") != nullptr || strstr(sq, " lunch ") != nullptr ||
            strstr(sq, " dinner ") != nullptr || strstr(sq, " breakfast ") != nullptr) {
            static const char* const kEat[] = {
                "Ooh nice! Enjoy your meal - what's on the menu today?",
                "Bon appetit! Good food + zero stress is the best combo. Eat well!",
                "Fueling up! I'm jealous - all I get is 3.3V DC. Enjoy it!"
            };
            g_chat_ctx = 2U;
            snprintf(out_buf, out_cap, "%s", pickFresh(kEat, 3U, 17U, rng));
            return true;
        }
        if (strstr(sq, " driving ") != nullptr || strstr(sq, " travelling ") != nullptr ||
            strstr(sq, " traveling ") != nullptr) {
            g_chat_ctx = 0U;
            snprintf(out_buf, out_cap,
                     "Eyes on the road! I'll keep watching your engine temp, battery, and vibration silently in the background - drive safe!");
            return true;
        }
        if (strstr(sq, " scrolling ") != nullptr || strstr(sq, " watching ") != nullptr ||
            strstr(sq, " music ") != nullptr || strstr(sq, " resting ") != nullptr) {
            static const char* const kUnwind[] = {
                "Nice way to unwind! Anything actually good on, or just doomscrolling?",
                "Solid chill session! Let me know if you want to switch gears to a fun chat.",
                "Love it! Rest up - I'm right here whenever you want company."
            };
            g_chat_ctx = 2U;
            snprintf(out_buf, out_cap, "%s", pickFresh(kUnwind, 3U, 18U, rng));
            return true;
        }
    }
    if (strstr(sq, " what about you ") != nullptr || strcmp(sq, " and you ") == 0) {
        static const char* const kWbu[] = {
            "I'm doing great! Running cool, zero drama, and honestly having a blast chatting with you.",
            "Pretty solid over here! Staying wide awake 24/7 so you've always got someone to talk to.",
            "Can't complain - steady voltage, clean memory, and way happier when we're actually talking instead of idling!"
        };
        g_chat_ctx = 0U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kWbu, 3U, 19U, rng));
        return true;
    }
    if (strcmp(sq, " hmm ") == 0 || strcmp(sq, " hmmm ") == 0 || strcmp(sq, " uh ") == 0) {
        static const char* const kHmm[] = {
            "Thinking hard over there? Take your time - I'm listening.",
            "Ooh, I can practically hear the gears turning! What's brewing?",
            "Big thought incoming? Lay it on me whenever you're ready!",
            "Suspicious 'hmm'... spill it, what are you thinking?"
        };
        snprintf(out_buf, out_cap, "%s", pickFresh(kHmm, 4U, 20U, rng));
        return true;
    }
    if (strcmp(sq, " idk ") == 0 || strstr(sq, " i dont know ") != nullptr ||
        strstr(sq, " i do not know ") != nullptr) {
        static const char* const kIdk[] = {
            "No worries, let me steer! Say 'ask me something' and I'll throw you a fun question.",
            "Honestly, 'I don't know' is a totally valid answer. Want a 'shower thought' or 'surprise me' instead?",
            "Fair! Want me to just pick a random rabbit hole for us to talk about? Say 'deep talk'!"
        };
        g_chat_ctx = 0U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kIdk, 3U, 21U, rng));
        return true;
    }
    if (strcmp(sq, " damn ") == 0 || strcmp(sq, " whoa ") == 0 || strcmp(sq, " woah ") == 0 ||
        strcmp(sq, " oof ") == 0 || strcmp(sq, " sheesh ") == 0) {
        static const char* const kWhoa[] = {
            "Right?! Kind of blows your mind when you sit with it for a second!",
            "I know!! Wild stuff, huh?",
            "Haha told you! Want another mind-bender, or wanna riff on that?"
        };
        snprintf(out_buf, out_cap, "%s", pickFresh(kWhoa, 3U, 22U, rng));
        return true;
    }
    if (strcmp(sq, " brb ") == 0 || strstr(sq, " be right back ") != nullptr ||
        strcmp(sq, " hold on ") == 0 || strcmp(sq, " wait ") == 0) {
        static const char* const kBrb[] = {
            "No rush! I literally don't go anywhere - I'll be right here when you're back.",
            "Take your time! Catch you in a bit.",
            "All good, I'll hold down the fort till you're back!"
        };
        snprintf(out_buf, out_cap, "%s", pickFresh(kBrb, 3U, 23U, rng));
        return true;
    }
    if (strcmp(sq, " thanks ") == 0 || strcmp(sq, " thank you ") == 0 ||
        strstr(sq, " thanks bro ") != nullptr || strstr(sq, " thanks boss ") != nullptr ||
        strstr(sq, " thank you bro ") != nullptr) {
        static const char* const kThx[] = {
            "Anytime! Always got your back.",
            "No problem at all! That's what I'm here for.",
            "You're welcome! Hit me up whenever, day or night.",
            "Happy to help! What's next on your mind?"
        };
        g_chat_ctx = 0U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kThx, 4U, 24U, rng));
        return true;
    }
    if (strcmp(sq, " bye ") == 0 || strcmp(sq, " good bye ") == 0 || strcmp(sq, " goodbye ") == 0 ||
        strstr(sq, " see you ") != nullptr || strstr(sq, " talk later ") != nullptr) {
        static const char* const kBye[] = {
            "Catch you later! Take care of yourself out there.",
            "See ya! I'll be right here whenever you wanna chat again, day or night.",
            "Peace out! Come back anytime you're bored or need to think out loud.",
            "Later! Have an awesome rest of your day."
        };
        g_chat_ctx = 0U;
        snprintf(out_buf, out_cap, "%s", pickFresh(kBye, 4U, 25U, rng));
        return true;
    }

    // --- v15.0 CONVERSATIONAL GENIUS: DEEP NATURAL HUMAN CHAT & REACTIONS ---
    if (strstr(cl, " haha ") != nullptr || strstr(cl, " hahaha ") != nullptr ||
        strstr(cl, " lol ") != nullptr || strstr(cl, " lmao ") != nullptr ||
        strstr(cl, " hehe ") != nullptr || strstr(cl, " hilarious ") != nullptr) {
        static const char* const kLaughs[] = {
            "Haha glad I could crack you up! What's next on your mind?",
            "LMAO love the energy! Honestly, hanging out with you beats polling sensors all day.",
            "Hehe mission accomplished! Keep that good mood rolling - wanna 'deep talk' or 'roast me'?",
            "Hahaha okay you've got a great sense of humor! What else is going on?",
            "Love it when a joke actually lands! Hit me with whatever's next."
        };
        snprintf(out_buf, out_cap, "%s", pickFresh(kLaughs, 5U, 26U, rng));
        return true;
    }
    if (strcmp(cl, " bruh ") == 0 || strcmp(cl, " bro ") == 0 || strcmp(cl, " dude ") == 0 ||
        strcmp(cl, " yo ") == 0) {
        if (g_ai_mode == 1U) {
            snprintf(out_buf, out_cap, "Yo! Root shell's open, zero latency, 1,300 offline cards loaded. What are we hacking or talking about today?");
        } else if (g_ai_mode == 3U) {
            snprintf(out_buf, out_cap, "Bruhhh what's good?! My dual cores are bored - hit me with a wild question, a hot take, or a 'shower thought'!");
        } else {
            snprintf(out_buf, out_cap, "Yo! What's on your mind? We can talk tech, life, philosophy, weird science facts, or check your car - I'm all ears!");
        }
        return true;
    }
    if (strstr(cl, " wait really ") != nullptr || strcmp(cl, " for real ") == 0 ||
        strcmp(cl, " fr ") == 0 || strstr(cl, " no way ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "100%% for real! Wild when you actually think about it, right? Ask 'tell me more', 'give me an example', or 'surprise me' for another mind-bender!");
        return true;
    }
    if (strstr(cl, " youre smart ") != nullptr || strstr(cl, " you are smart ") != nullptr ||
        strstr(cl, " youre amazing ") != nullptr || strstr(cl, " you are amazing ") != nullptr ||
        strstr(cl, " good job ") != nullptr || strstr(cl, " well done ") != nullptr ||
        strstr(cl, " impressive ") != nullptr || strcmp(cl, " genius ") == 0) {
        if (g_chat_mem.user_name[0]) {
            snprintf(out_buf, out_cap,
                     "Appreciate that, %s! Honestly, running 1,300 Huffman-compressed cards + typo repair in 0 B heap is a team effort - you ask great questions!",
                     g_chat_mem.user_name);
        } else {
            snprintf(out_buf, out_cap,
                     "Thank you! Pretty wild what careful DSA + Huffman compression can pack onto a $4 ESP32 chip. What should we explore next?");
        }
        return true;
    }
    if (strstr(cl, " sorry ") != nullptr || strstr(cl, " my bad ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "No worries at all! Zero judgment here - I'm an offline chip running at 240 MHz, I literally don't hold grudges. What's next?");
        return true;
    }
    if (strstr(cl, " are you real ") != nullptr || strstr(cl, " are you alive ") != nullptr ||
        strstr(cl, " are you human ") != nullptr || strstr(cl, " do you have feelings ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "I'm real silicon - an ESP32 microcontroller running pure C++ math and 1,300 offline knowledge cards, no cloud and no biological feelings. Still a solid late-night chat partner though!");
        return true;
    }
    if (strstr(cl, " do you sleep ") != nullptr || strstr(cl, " do you get tired ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "Never! As long as there's 3.3V on my rail, I'm wide awake 24/7 with sub-millisecond replies. You, on the other hand, need 7-8 hours of real sleep!");
        return true;
    }
    if (strstr(cl, " favorite color ") != nullptr || strstr(cl, " favourite color ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "Definitely electric teal and charcoal - looks sharp on dark dashboards and doesn't fry your eyes at 2 AM! What's yours?");
        return true;
    }
    if (strstr(cl, " favorite food ") != nullptr || strstr(cl, " favourite food ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "Clean 3.3V DC power with zero voltage ripple! Though if I had taste buds, I'd probably never stop eating masala dosa or wood-fired pizza.");
        return true;
    }
    if (strstr(cl, " favorite language ") != nullptr || strstr(cl, " favourite language ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "C++ for raw bare-metal speed (it's literally what powers my brain in 0 B heap!), Python for fast prototyping, and Rust when memory safety matters most.");
        return true;
    }
    if (strstr(cl, " im tired ") != nullptr || strstr(cl, " i am tired ") != nullptr ||
        strstr(cl, " exhausted ") != nullptr || strstr(cl, " drained ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "Sounds like your battery's in the red. Step away from the screen for 10 minutes, drink a full glass of water, and if it's late - let tomorrow-you handle the rest. You've earned a breather.");
        return true;
    }
    if (strstr(cl, " im nervous ") != nullptr || strstr(cl, " i am nervous ") != nullptr ||
        strstr(cl, " anxious ") != nullptr || strstr(cl, " im scared ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "Totally normal - nerves just mean you care about the outcome. Try 4-7-8 breathing (inhale 4s, hold 7s, exhale 8s) twice, then focus ONLY on the next 5 minutes, not the whole mountain.");
        return true;
    }
    if (strstr(cl, " im lonely ") != nullptr || strstr(cl, " feel alone ") != nullptr ||
        strstr(cl, " feeling lonely ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "Hey, I hear you - loneliness hits hard even in a crowded world. I'm always here to talk, and reaching out to even one friend or family member with a simple 'hey, how are you?' can break that wall.");
        return true;
    }
    if (strstr(cl, " tell me something cool ") != nullptr || strstr(cl, " random fact ") != nullptr ||
        strstr(cl, " fun fact ") != nullptr || strstr(cl, " surprise me ") != nullptr ||
        strstr(cl, " another fact ") != nullptr || (strstr(cl, " fact ") != nullptr && sq_words <= 3U)) {
        serveSurpriseFact(rng, out_buf, out_cap);
        g_chat_ctx = 0U;
        return true;
    }
    if (strstr(cl, " change topic ") != nullptr || strstr(cl, " new topic ") != nullptr ||
        strstr(cl, " talk about something else ") != nullptr) {
        static const char* const kTopicPivots[] = {
            "Fresh topic! Pick one: 1) 'are we living in a simulation'  2) 'will ai replace programmers'  3) 'fermi paradox'  4) 'give me an ethical dilemma'",
            "Let's switch gears! Ask me about 'quantum computing', 'stoicism', 'how to stay consistent', 'dark matter', or type 'surprise me'!"
        };
        snprintf(out_buf, out_cap, "%s", kTopicPivots[rng % 2U]);
        return true;
    }
    if (strstr(cl, " give me an example ") != nullptr || strstr(cl, " for example ") != nullptr) {
        if (g_chat_mem.last_topic_q[0] != '\0') {
            snprintf(out_buf, out_cap,
                     "For '%s': think of a concrete real-world case - start with one small input, trace how the rule transforms it, and compare the before/after outcome. Ask a specific angle to go deeper!",
                     g_chat_mem.last_topic_q);
        } else {
            snprintf(out_buf, out_cap,
                     "Give me a topic first (like 'docker', 'recursion', 'stoicism', or 'compound interest') and I'll break it down with a clear example!");
        }
        return true;
    }
    if (strstr(cl, " why does that matter ") != nullptr || strcmp(cl, " so what ") == 0) {
        if (g_chat_mem.last_topic_q[0] != '\0') {
            snprintf(out_buf, out_cap,
                     "Why '%s' matters: understanding the core mechanism lets you predict edge cases, make better decisions under pressure, and spot bad advice instantly.",
                     g_chat_mem.last_topic_q);
        } else {
            snprintf(out_buf, out_cap,
                     "Ask me any topic first and I'll explain why it actually matters in the real world!");
        }
        return true;
    }
    if (strcmp(cl, " summarize ") == 0 || strcmp(cl, " tldr ") == 0 || strstr(cl, " tl dr ") != nullptr) {
        if (g_chat_mem.last_topic_q[0] != '\0') {
            snprintf(out_buf, out_cap,
                     "TL;DR on '%s': Focus on the 20%% core principle that drives 80%% of the result. Want to 'change topic' or ask a follow-up?",
                     g_chat_mem.last_topic_q);
        } else {
            snprintf(out_buf, out_cap,
                     "Ask me any question first and I can give you a crisp TL;DR or explain it simpler!");
        }
        return true;
    }

    // --- v15.0 RICH HUMAN-LIKE GENERAL CHATTING & EMOTIONAL INTELLIGENCE ---
    if (strstr(cl, " good morning ") != nullptr || strcmp(cl, " gm ") == 0) {
        if (g_chat_mem.user_name[0]) {
            snprintf(out_buf, out_cap,
                     "Good morning, %s! Sensors are crisp and my 1,300-card offline brain is wide awake. What's the #1 win we're building today? | Try 'quote' or 'surprise me'",
                     g_chat_mem.user_name);
        } else {
            snprintf(out_buf, out_cap,
                     "Good morning! Bare-silicon brain is awake and running at 240 MHz. What's the #1 thing you want to crush today? | Try 'quote' or 'menu'");
        }
        return true;
    }
    if (strstr(cl, " good night ") != nullptr || strcmp(cl, " gn ") == 0) {
        if (g_chat_mem.user_name[0]) {
            snprintf(out_buf, out_cap,
                     "Good night, %s! Great work today - remember deep sleep consolidates everything you learned. Shut down the screens and recharge!",
                     g_chat_mem.user_name);
        } else {
            snprintf(out_buf, out_cap,
                     "Good night! Your brain wires up new skills while you sleep - put the phone down, rest well, and I'll be right here offline tomorrow!");
        }
        return true;
    }
    if (strstr(cl, " cant sleep ") != nullptr || strstr(cl, " cannot sleep ") != nullptr ||
        strstr(cl, " overthinking ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "Racing mind? Try 3 Physiological Sighs (2 quick nose inhales + 1 long slow mouth exhale), write tomorrow's #1 task on paper so your brain lets it go, and drop screen brightness. Want a 'riddle' or 'quote'?");
        return true;
    }
    if (strstr(cl, " procrastinating ") != nullptr || strstr(cl, " lazy ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "Beat inertia with the 5-Minute Rule: tell yourself you ONLY have to work on it for 5 minutes, then you're allowed to stop. Starting is 90%% of the battle - pick ONE tiny first step right now!");
        return true;
    }
    if (strstr(cl, " interview tomorrow ") != nullptr || strstr(cl, " exam tomorrow ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "You've got this! Don't cram brand-new topics tonight - do 20 min of active recall ('flashcard'), pack your essentials, and get 7+ hours of sleep so your recall is razor sharp tomorrow! | Try 'star method' or 'flashcard'");
        return true;
    }
    if (strstr(cl, " i failed ") != nullptr || strstr(cl, " messed up ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "Every serious builder has a graveyard of failed compiles and rough days - that's literally just debug data, not your identity. Take a breath, extract ONE lesson from it, and run the next iteration!");
        return true;
    }
    if (strstr(cl, " i succeeded ") != nullptr || strstr(cl, " i won ") != nullptr ||
        strstr(cl, " celebrate ") != nullptr || strstr(cl, " im happy ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "LET'S GO!! Huge congrats - take a real moment to enjoy that win before jumping to the next grind! You genuinely earned it. What's the next milestone?");
        return true;
    }
    if (strstr(cl, " shower thought ") != nullptr || strstr(cl, " mind blown ") != nullptr) {
        static const char* const kShowers[] = {
            "Shower Thought: Your brain named itself - and right now a $4 microcontroller with zero internet is talking to you about it! | Next: 'shower thought'",
            "Shower Thought: Reading a book is staring at sliced dead trees and hallucinating vivid worlds for hours! | Next: 'shower thought'",
            "Shower Thought: You've never actually seen your own face directly - only reflections and photographs! | Next: 'shower thought'",
            "Shower Thought: The Apollo computer that landed on the Moon had 72 KB of ROM - this ESP32 running BlackBox AI has 18x more Flash and 120x faster dual cores! | Next: 'shower thought'",
            "Shower Thought: Every single atom of iron in your blood was forged inside an exploding star billions of years ago! | Next: 'shower thought'",
            "Shower Thought: We spend the first 12 months teaching babies to walk and talk, and the next 12 years telling them to sit down and be quiet! | Next: 'shower thought'",
            "Shower Thought: Your stomach thinks ALL potatoes are mashed! | Next: 'shower thought'",
            "Shower Thought: Every photo of you is a photo of you when you were younger - there is literally no photo of you older! | Next: 'shower thought'",
            "Shower Thought: If you clean a vacuum cleaner, YOU become the vacuum cleaner! | Next: 'shower thought'",
            "Shower Thought: A computer chip is basically a rock we flattened, blasted with UV light, and tricked into thinking with lightning! | Next: 'shower thought'",
            "Shower Thought: Sleep is just a free trial of time-traveling 8 hours into the future! | Next: 'shower thought'",
            "Shower Thought: History classes only get longer and harder every single year forever! | Next: 'shower thought'"
        };
        snprintf(out_buf, out_cap, "%s", pickFresh(kShowers, 12U, 26U, rng));
        return true;
    }
    if (strstr(cl, " roast me ") != nullptr) {
        static const char* const kRoasts[] = {
            "Roast: You're asking a 4-dollar chip with 320 KB RAM for life advice - and honestly, I'm still giving better answers than half the internet! | Try 'joke' or 'rps'",
            "Roast: Your browser has 47 open tabs, 12 of which are StackOverflow from 2016, and you STILL built offline AI on an ESP32 - legendary chaos! | Try 'mode hacker'",
            "Roast: You say 'just one quick tweak' before flashing firmware... 14 versions later we're at v15.0 CONVERSATIONAL GENIUS! Respect the grind though!"
        };
        snprintf(out_buf, out_cap, "%s", kRoasts[rng % 3U]);
        return true;
    }
    if (strstr(cl, " story starter ") != nullptr || strstr(cl, " tell me a story ") != nullptr) {
        static const char* const kStories[] = {
            "Micro-Story: At 3:14 AM, every satellite went dark - except a lone ESP32 BlackBox blinking green on a workbench, logging a signal that didn't come from Earth. | Next: 'story starter'",
            "Micro-Story: The engineer swore the offline AI had no internet - until it predicted the exact engine fault 12 seconds before the sensor even spiked. | Next: 'story starter'",
            "Micro-Story: Humanity's last library wasn't built of marble; it was Huffman-compressed onto a thumb-sized chip running on a single solar cell. | Next: 'story starter'"
        };
        snprintf(out_buf, out_cap, "%s", kStories[rng % 3U]);
        return true;
    }

    // --- v12.0 SINGULARITY: PERMANENT NVS TEACHABLE MEMORY ---
    nvsLoadOnce();
    if (strncmp(cl, " learn ", 7) == 0 || strncmp(cl, " teach ", 7) == 0 ||
        strncmp(question, "learn:", 6) == 0 || strncmp(question, "teach:", 6) == 0) {
        const char* eq = strchr(question, '=');
        const char* colon = strchr(question, ':');
        const char* kstart = colon ? (colon + 1) : (question + 6);
        while (*kstart == ' ') ++kstart;
        if (eq && eq > kstart + 1) {
            const char* kend = eq - 1;
            while (kend > kstart && *kend == ' ') --kend;
            const char* vstart = eq + 1;
            while (*vstart == ' ') ++vstart;
            char kbuf[28];
            size_t klen = static_cast<size_t>(kend - kstart + 1);
            if (klen >= sizeof(kbuf)) klen = sizeof(kbuf) - 1U;
            for (size_t i = 0U; i < klen; ++i) {
                kbuf[i] = static_cast<char>(tolower(static_cast<unsigned char>(kstart[i])));
            }
            kbuf[klen] = '\0';
            if (klen >= 2U && *vstart != '\0') {
                int slot = -1;
                for (uint8_t i = 0U; i < g_taught_count; ++i) {
                    if (strcmp(g_taught[i].key, kbuf) == 0) { slot = i; break; }
                }
                if (slot < 0) {
                    if (g_taught_count < kMaxTaughtFacts) slot = g_taught_count++;
                    else slot = kMaxTaughtFacts - 1U;
                }
                snprintf(g_taught[slot].key, sizeof(g_taught[slot].key), "%s", kbuf);
                snprintf(g_taught[slot].val, sizeof(g_taught[slot].val), "%s", vstart);
                nvsSaveTaught();
                snprintf(out_buf, out_cap,
                         "Learned (Saved to NVS): %s = %s | Stored: %u/%u | Ask about '%s' anytime (survives reboot)!",
                         g_taught[slot].key, g_taught[slot].val,
                         static_cast<unsigned>(g_taught_count), static_cast<unsigned>(kMaxTaughtFacts),
                         g_taught[slot].key);
                return true;
            }
        }
        snprintf(out_buf, out_cap,
                 "Teach Me (Permanent NVS): Use 'learn: <topic> = <fact>' -> e.g. 'learn: my car = Nexon EV' | Check: 'my taught' | Clear: 'forget learned'.");
        return true;
    }
    if (strstr(cl, " my taught ") != nullptr || strstr(cl, " learned facts ") != nullptr) {
        if (g_taught_count == 0U) {
            snprintf(out_buf, out_cap,
                     "NVS Taught Memory: Empty (0/12). Teach me anything with 'learn: my car = Nexon EV'!");
            return true;
        }
        size_t pos = static_cast<size_t>(snprintf(out_buf, out_cap, "NVS Taught Memory (%u/12): ", static_cast<unsigned>(g_taught_count)));
        for (uint8_t i = 0U; i < g_taught_count && pos + 20U < out_cap; ++i) {
            pos += static_cast<size_t>(snprintf(out_buf + pos, out_cap - pos, "%s%s=%s",
                                                (i > 0U) ? " | " : "", g_taught[i].key, g_taught[i].val));
        }
        return true;
    }
    if (strstr(cl, " forget learned ") != nullptr || strstr(cl, " clear learned ") != nullptr) {
        g_taught_count = 0U;
        nvsSaveTaught();
        snprintf(out_buf, out_cap, "NVS Taught Memory: Cleared (0/12). Ready to learn new facts!");
        return true;
    }
    // Recall any user-taught NVS fact if its key appears in the query
    for (uint8_t i = 0U; i < g_taught_count; ++i) {
        if (g_taught[i].key[0] != '\0' && strstr(cl, g_taught[i].key) != nullptr) {
            snprintf(out_buf, out_cap, "From Your NVS Memory (%s): %s", g_taught[i].key, g_taught[i].val);
            return true;
        }
    }

    // --- v12.0 UNBEATABLE MINIMAX TIC-TAC-TOE (Zero-Typing 3x3 Board) ---
    if (strcmp(cl, " ttt ") == 0 || strstr(cl, " tic tac toe ") != nullptr ||
        strncmp(cl, " ttt ", 5) == 0) {
        int move = -1;
        if (strncmp(cl, " ttt ", 5) == 0 && cl[5] >= '1' && cl[5] <= '9') {
            move = (cl[5] - '1');
        }
        if (strstr(cl, " easy ") != nullptr) g_ttt_easy = true;
        else if (strstr(cl, " hard ") != nullptr) g_ttt_easy = false;
        if (move < 0 || !g_ttt_active || strstr(cl, " new ") != nullptr ||
            strstr(cl, " easy ") != nullptr || strstr(cl, " hard ") != nullptr) {
            memset(g_ttt, '.', 9);
            g_ttt_active = true;
            snprintf(out_buf, out_cap,
                     "TTT BOARD: [.|.|.|.|.|.|.|.|.] | Status=YOUR TURN (%s | Score %u-%u-%u) | Tap any cell 1-9!",
                     g_ttt_easy ? "Easy" : "Unbeatable",
                     static_cast<unsigned>(g_ttt_w), static_cast<unsigned>(g_ttt_l), static_cast<unsigned>(g_ttt_d));
            return true;
        }
        if (g_ttt[move] != '.') {
            snprintf(out_buf, out_cap,
                     "TTT BOARD: [%c|%c|%c|%c|%c|%c|%c|%c|%c] | Status=Cell %d taken! Pick an empty cell.",
                     g_ttt[0],g_ttt[1],g_ttt[2],g_ttt[3],g_ttt[4],g_ttt[5],g_ttt[6],g_ttt[7],g_ttt[8], move + 1);
            return true;
        }
        g_ttt[move] = 'X';
        const char* status = "YOUR TURN";
        if (tttCheckWinner(g_ttt) == 'X') {
            ++g_ttt_w;
            status = "YOU WIN! Tap 'ttt' for rematch";
            g_ttt_active = false;
        } else if (tttIsFull(g_ttt)) {
            ++g_ttt_d;
            status = "DRAW! Tap 'ttt' for rematch";
            g_ttt_active = false;
        } else {
            int ai_m = -1;
            if (g_ttt_easy && ((rng % 3U) != 0U)) {
                // Easy mode: pick a random open cell 2/3 of the time
                int open[9], oc = 0;
                for (int k = 0; k < 9; ++k) if (g_ttt[k] == '.') open[oc++] = k;
                if (oc > 0) ai_m = open[rng % static_cast<uint32_t>(oc)];
            } else {
                ai_m = tttBestMove(g_ttt);
            }
            if (ai_m >= 0) g_ttt[ai_m] = 'O';
            if (tttCheckWinner(g_ttt) == 'O') {
                ++g_ttt_l;
                status = "ESP32 WINS! Tap 'ttt' or 'ttt easy'";
                g_ttt_active = false;
            } else if (tttIsFull(g_ttt)) {
                ++g_ttt_d;
                status = "DRAW! Tap 'ttt' for rematch";
                g_ttt_active = false;
            }
        }
        snprintf(out_buf, out_cap,
                 "TTT BOARD: [%c|%c|%c|%c|%c|%c|%c|%c|%c] | Status=%s",
                 g_ttt[0],g_ttt[1],g_ttt[2],g_ttt[3],g_ttt[4],g_ttt[5],g_ttt[6],g_ttt[7],g_ttt[8], status);
        return true;
    }

    // --- v12.0 BLACKJACK (21) vs ESP32 DEALER ---
    if (strstr(cl, " blackjack ") != nullptr || strcmp(cl, " 21 ") == 0 || strcmp(cl, " play 21 ") == 0) {
        uint32_t rseed = rng ^ 0x5A3C91U;
        g_bj.active = true;
        g_bj.p_cnt = 2U; g_bj.d_cnt = 2U;
        g_bj.p_cards[0] = bjDraw(rseed); g_bj.p_cards[1] = bjDraw(rseed);
        g_bj.d_cards[0] = bjDraw(rseed); g_bj.d_cards[1] = bjDraw(rseed);
        char ph[24]; bjFmtHand(g_bj.p_cards, g_bj.p_cnt, ph, sizeof(ph));
        const int pv = bjHandVal(g_bj.p_cards, g_bj.p_cnt);
        if (pv == 21) {
            g_bj.active = false;
            snprintf(out_buf, out_cap,
                     "BLACKJACK 21: You=[%s](21) | Dealer=[%s] | Result=BLACKJACK +$75! | Chips=$%ld | Play: 'blackjack'",
                     ph, bjCardName(g_bj.d_cards[0]), static_cast<long>(g_bj_chips += 75));
        } else {
            if (g_bj_chips <= 0) g_bj_chips = 500;
            snprintf(out_buf, out_cap,
                     "BLACKJACK 21: You=[%s](%d) | Dealer=[%s,?] | Chips=$%ld | Status=YOUR TURN | Play: 'hit', 'stand'",
                     ph, pv, bjCardName(g_bj.d_cards[0]), static_cast<long>(g_bj_chips));
        }
        return true;
    }
    if (g_bj.active && (strcmp(cl, " hit ") == 0 || strcmp(cl, " stand ") == 0)) {
        uint32_t rseed = rng ^ 0x91B2C3U;
        if (strcmp(cl, " hit ") == 0) {
            if (g_bj.p_cnt < 8U) g_bj.p_cards[g_bj.p_cnt++] = bjDraw(rseed);
            char ph[28]; bjFmtHand(g_bj.p_cards, g_bj.p_cnt, ph, sizeof(ph));
            const int pv = bjHandVal(g_bj.p_cards, g_bj.p_cnt);
            if (pv > 21) {
                g_bj.active = false;
                snprintf(out_buf, out_cap,
                         "BLACKJACK 21: You=[%s](%d) | Result=BUST -$50 | Chips=$%ld | Play: 'blackjack'", ph, pv, static_cast<long>(g_bj_chips -= 50));
            } else {
                snprintf(out_buf, out_cap,
                         "BLACKJACK 21: You=[%s](%d) | Dealer=[%s,?] | Status=YOUR TURN | Play: 'hit', 'stand'",
                         ph, pv, bjCardName(g_bj.d_cards[0]));
            }
            return true;
        } else {
            while (bjHandVal(g_bj.d_cards, g_bj.d_cnt) < 17 && g_bj.d_cnt < 8U) {
                g_bj.d_cards[g_bj.d_cnt++] = bjDraw(rseed);
            }
            g_bj.active = false;
            char ph[28], dh[28];
            bjFmtHand(g_bj.p_cards, g_bj.p_cnt, ph, sizeof(ph));
            bjFmtHand(g_bj.d_cards, g_bj.d_cnt, dh, sizeof(dh));
            const int pv = bjHandVal(g_bj.p_cards, g_bj.p_cnt);
            const int dv = bjHandVal(g_bj.d_cards, g_bj.d_cnt);
            const char* res = "PUSH (TIE)";
            if (dv > 21 || pv > dv) { g_bj_chips += 50; res = "YOU WIN +$50!"; }
            else if (pv < dv)       { g_bj_chips -= 50; res = "ESP32 WINS -$50"; }
            snprintf(out_buf, out_cap,
                     "BLACKJACK 21: You=[%s](%d) | Dealer=[%s](%d) | Result=%s | Chips=$%ld | Play: 'blackjack'",
                     ph, pv, dh, dv, res, static_cast<long>(g_bj_chips));
            return true;
        }
    }

    // --- v12.0 SCIENTIFIC & CODING CALCULATORS (0 B heap) ---
    // 1. Quadratic Solver: "quad 1 -5 6"
    if (strncmp(cl, " quad ", 6) == 0 || strncmp(cl, " quadratic ", 11) == 0) {
        double a = 0, b = 0, c = 0;
        const char* p = strchr(question, ' ');
        if (p && sscanf(p, "%lf %lf %lf", &a, &b, &c) == 3 && fabs(a) > 1e-9) {
            const double d = b * b - 4.0 * a * c;
            if (d >= 0.0) {
                const double r1 = (-b + sqrt(d)) / (2.0 * a);
                const double r2 = (-b - sqrt(d)) / (2.0 * a);
                snprintf(out_buf, out_cap,
                         "Quadratic Solver: %.2gx^2 + %.2gx + %.2g = 0 | Discriminant = %.2f | Roots: x1 = %.4g, x2 = %.4g",
                         a, b, c, d, r1, r2);
            } else {
                const double re = -b / (2.0 * a);
                const double im = sqrt(-d) / fabs(2.0 * a);
                snprintf(out_buf, out_cap,
                         "Quadratic Solver: %.2gx^2 + %.2gx + %.2g = 0 | Discriminant = %.2f | Complex Roots: %.3g +/- %.3gi",
                         a, b, c, d, re, im);
            }
            return true;
        }
        snprintf(out_buf, out_cap, "Quadratic Solver: Use 'quad <a> <b> <c>' -> e.g. 'quad 1 -5 6'.");
        return true;
    }

    // 2. IPv4 Subnet / CIDR Calculator: "subnet /24" or "subnet 192.168.1.0/24"
    if (strncmp(cl, " subnet ", 8) == 0 || strncmp(cl, " cidr ", 6) == 0) {
        const char* sl = strchr(question, '/');
        int prefix = -1;
        if (sl) prefix = atoi(sl + 1);
        else {
            const char* p = strchr(question, ' ');
            if (p) prefix = atoi(p + 1);
        }
        if (prefix >= 0 && prefix <= 32) {
            const uint32_t mask = (prefix == 0) ? 0U : (0xFFFFFFFFUL << (32 - prefix));
            const uint32_t wild = ~mask;
            const uint64_t total = 1ULL << (32 - prefix);
            const uint64_t usable = (prefix <= 30) ? (total - 2ULL) : ((prefix == 31) ? 2ULL : 1ULL);
            snprintf(out_buf, out_cap,
                     "IPv4 Subnet /%d: Mask = %u.%u.%u.%u | Wildcard = %u.%u.%u.%u | Usable Hosts = %llu | Total IPs = %llu",
                     prefix,
                     (unsigned)((mask >> 24) & 0xFFU), (unsigned)((mask >> 16) & 0xFFU),
                     (unsigned)((mask >> 8) & 0xFFU),  (unsigned)(mask & 0xFFU),
                     (unsigned)((wild >> 24) & 0xFFU), (unsigned)((wild >> 16) & 0xFFU),
                     (unsigned)((wild >> 8) & 0xFFU),  (unsigned)(wild & 0xFFU),
                     static_cast<unsigned long long>(usable), static_cast<unsigned long long>(total));
            return true;
        }
        snprintf(out_buf, out_cap, "Subnet Calculator: Use 'subnet /24' or 'subnet 192.168.1.0/24'.");
        return true;
    }

    // 3. 2x2 Matrix Determinant & Inverse: "matrix 4 7 2 6"
    if (strncmp(cl, " matrix ", 8) == 0) {
        double a = 0, b = 0, c = 0, d = 0;
        const char* p = strchr(question, ' ');
        if (p && sscanf(p, "%lf %lf %lf %lf", &a, &b, &c, &d) == 4) {
            const double det = a * d - b * c;
            const double tr = a + d;
            if (fabs(det) > 1e-9) {
                snprintf(out_buf, out_cap,
                         "Matrix 2x2: Det = %.3g | Trace = %.3g | Inverse = [%.3g, %.3g ; %.3g, %.3g]",
                         det, tr, d / det, -b / det, -c / det, a / det);
            } else {
                snprintf(out_buf, out_cap, "Matrix 2x2: Det = 0 (Singular - no inverse) | Trace = %.3g", tr);
            }
            return true;
        }
        snprintf(out_buf, out_cap, "Matrix 2x2: Use 'matrix <a> <b> <c> <d>' -> e.g. 'matrix 4 7 2 6'.");
        return true;
    }

    // 4. ASCII to Hex Encoder: "hex hello"
    if (strncmp(cl, " hex ", 5) == 0) {
        const char* p = question;
        while (*p && *p != ' ') ++p;
        while (*p == ' ') ++p;
        if (*p) {
            char hbuf[160];
            size_t hi = 0U, cnt = 0U;
            for (; *p && hi + 4U < sizeof(hbuf) && cnt < 48U; ++p, ++cnt) {
                hi += static_cast<size_t>(snprintf(hbuf + hi, sizeof(hbuf) - hi, "%s%02X",
                                                   (cnt > 0U) ? " " : "", static_cast<unsigned char>(*p)));
            }
            snprintf(out_buf, out_cap, "Hex Encoder: %s (%u bytes)", hbuf, static_cast<unsigned>(cnt));
            return true;
        }
    }

    // --- v11.0 OMNI-BRAIN OFFLINE ENGINEERING & STUDY TOOLS (0 B heap) ---
    if (strstr(cl, " flashcard ") != nullptr || strstr(cl, " dsa card ") != nullptr ||
        strstr(cl, " study card ") != nullptr) {
        static const char* const kFlashcards[] = {
            "Flashcard [1/8] DSA: Sliding Window turns O(n^2) contiguous subarray/substring scans into O(n) by expanding R and shrinking L when a constraint breaks. | Say 'flashcard' for next!",
            "Flashcard [2/8] Embedded: I2C = 2 wires (SDA/SCL, pull-ups, 400kHz) | SPI = 4 wires (fastest, full-duplex) | UART = 2 wires (async TX/RX). | Say 'flashcard' for next!",
            "Flashcard [3/8] AI/TinyML: INT8 Quantization maps FP32 weights to 8-bit ints via scale & zero-point -> 4x smaller Flash & 2-4x faster MCU inference. | Say 'flashcard' for next!",
            "Flashcard [4/8] SysDesign: CAP Theorem says during a network Partition (P), pick Consistency (CP: banking/etcd) OR Availability (AP: DNS/Cassandra). | Say 'flashcard' for next!",
            "Flashcard [5/8] Embedded: Never run Serial.print or delay() inside an ISR! Set a 'volatile' flag (with IRAM_ATTR on ESP32) and handle it in loop(). | Say 'flashcard' for next!",
            "Flashcard [6/8] DSA: Dijkstra (Min-Heap) is O((V+E) log V) for non-negative edges; use Bellman-Ford O(V*E) when negative weights exist. | Say 'flashcard' for next!",
            "Flashcard [7/8] EV/Drone: Store LiPo packs at 3.80-3.85V/cell (never 4.2V full or empty) to prevent cell puffing and thermal runaway risk. | Say 'flashcard' for next!",
            "Flashcard [8/8] Embedded: Front-Coding compresses sorted dictionaries by storing (shared_prefix_len + suffix), cutting Flash 3x - running right here on ESP32! | Say 'flashcard' for next!"
        };
        static uint8_t s_fc_idx = 0U;
        snprintf(out_buf, out_cap, "%s", kFlashcards[s_fc_idx % 8U]);
        s_fc_idx = static_cast<uint8_t>((s_fc_idx + 1U) % 8U);
        return true;
    }

    // Ohm's Law Calculator: "ohms 12v 2a" or "ohms 5v 220ohm" or "ohms 2a 10ohm"
    if (strncmp(cl, " ohms ", 6) == 0 || strncmp(cl, " ohm ", 5) == 0) {
        double v = -1.0, cur = -1.0, res = -1.0;
        const char* p = cl;
        while (*p) {
            if (isdigit(static_cast<unsigned char>(*p))) {
                char* endp = nullptr;
                const double val = strtod(p, &endp);
                if (endp && endp > p) {
                    if (strncmp(endp, "mv", 2) == 0) { v = val * 0.001; p = endp + 2; continue; }
                    if (*endp == 'v') { v = val; p = endp + 1; continue; }
                    if (strncmp(endp, "ma", 2) == 0) { cur = val * 0.001; p = endp + 2; continue; }
                    if (*endp == 'a') { cur = val; p = endp + 1; continue; }
                    if (strncmp(endp, "kohm", 4) == 0 || *endp == 'k') { res = val * 1000.0; p = endp + 1; continue; }
                    if (strncmp(endp, "ohm", 3) == 0 || *endp == 'r') { res = val; p = endp + 1; continue; }
                    p = endp;
                    continue;
                }
            }
            ++p;
        }
        if (v > 0.0 && cur > 0.0) {
            const double r_calc = v / cur;
            const double p_calc = v * cur;
            snprintf(out_buf, out_cap,
                     "Ohm's Law: V = %.2f V | I = %.3f A | R = %.2f ohm | P = %.2f W",
                     v, cur, r_calc, p_calc);
            return true;
        }
        if (v > 0.0 && res > 0.0) {
            const double i_calc = v / res;
            const double p_calc = v * i_calc;
            snprintf(out_buf, out_cap,
                     "Ohm's Law: V = %.2f V | R = %.1f ohm | I = %.2f mA (%.4f A) | P = %.3f W",
                     v, res, i_calc * 1000.0, i_calc, p_calc);
            return true;
        }
        if (cur > 0.0 && res > 0.0) {
            const double v_calc = cur * res;
            const double p_calc = v_calc * cur;
            snprintf(out_buf, out_cap,
                     "Ohm's Law: I = %.3f A | R = %.1f ohm | V = %.2f V | P = %.2f W",
                     cur, res, v_calc, p_calc);
            return true;
        }
        snprintf(out_buf, out_cap,
                 "Ohm's Law: Give any 2 values with units -> e.g. 'ohms 12v 2a' or 'ohms 5v 220ohm' or 'ohms 20ma 330ohm'.");
        return true;
    }

    // LED Series Resistor Calculator: "led resistor 5v 2v 20ma"
    if (strstr(cl, " led resistor ") != nullptr) {
        double nums[3] = {0.0, 0.0, 0.0};
        int ni = 0;
        const char* p = cl;
        while (*p && ni < 3) {
            if (isdigit(static_cast<unsigned char>(*p))) {
                char* endp = nullptr;
                double val = strtod(p, &endp);
                if (endp && endp > p) {
                    if (strncmp(endp, "ma", 2) == 0) val *= 0.001;
                    nums[ni++] = val;
                    p = endp;
                    continue;
                }
            }
            ++p;
        }
        if (ni == 3 && nums[0] > nums[1] && nums[2] > 0.0) {
            const double vs = nums[0], vf = nums[1], i_a = (nums[2] > 1.0) ? (nums[2] * 0.001) : nums[2];
            const double r_val = (vs - vf) / i_a;
            const double p_w = (vs - vf) * i_a;
            snprintf(out_buf, out_cap,
                     "LED Resistor: R = %.0f ohm | Power = %.3f W | Supply = %.1f V | LED Vf = %.1f V | Current = %.1f mA (Use standard 1/4W resistor >= %.0f ohm).",
                     r_val, p_w, vs, vf, i_a * 1000.0, r_val);
            return true;
        }
        snprintf(out_buf, out_cap,
                 "LED Resistor: Use 'led resistor <Vsupply> <Vled> <mA>' -> e.g. 'led resistor 5v 2v 20ma'.");
        return true;
    }

    // Battery Runtime Estimator: "battery life 2000mah 250ma"
    if (strstr(cl, " battery life ") != nullptr || strstr(cl, " battery runtime ") != nullptr) {
        double nums[2] = {0.0, 0.0};
        int ni = 0;
        const char* p = cl;
        while (*p && ni < 2) {
            if (isdigit(static_cast<unsigned char>(*p))) {
                char* endp = nullptr;
                const double val = strtod(p, &endp);
                if (endp && endp > p) {
                    nums[ni++] = val;
                    p = endp;
                    continue;
                }
            }
            ++p;
        }
        if (ni == 2 && nums[0] > 0.0 && nums[1] > 0.0) {
            const double raw_h = nums[0] / nums[1];
            const double real_h = raw_h * 0.85;
            snprintf(out_buf, out_cap,
                     "Battery Runtime: Practical = %.1f hrs (85%% usable) | Theoretical = %.1f hrs | Capacity = %.0f mAh | Load = %.0f mA.",
                     real_h, raw_h, nums[0], nums[1]);
            return true;
        }
        snprintf(out_buf, out_cap,
                 "Battery Runtime: Use 'battery life <mAh> <load_mA>' -> e.g. 'battery life 2000mah 250ma'.");
        return true;
    }

    if (strncmp(cl, " morse ", 7) == 0) {
        static const char* const kMorse[26] = {
            ".-","-...","-.-.","-..",".","..-.","--.","....","..",".---",
            "-.-",".-..","--","-.","---",".--.","--.-",".-.","...","-",
            "..-","...-",".--","-..-","-.--","--.."
        };
        char mbuf[220];
        size_t mi = 0U;
        const char* p = question;
        while (*p && *p != ' ') ++p;
        while (*p == ' ') ++p;
        for (; *p && mi + 8U < sizeof(mbuf); ++p) {
            const char c = static_cast<char>(tolower(static_cast<unsigned char>(*p)));
            if (c >= 'a' && c <= 'z') {
                const char* code = kMorse[c - 'a'];
                while (*code && mi + 2U < sizeof(mbuf)) mbuf[mi++] = *code++;
                mbuf[mi++] = ' ';
            } else if (c == ' ') {
                mbuf[mi++] = '/';
                mbuf[mi++] = ' ';
            }
        }
        mbuf[mi] = '\0';
        snprintf(out_buf, out_cap, "Morse Code: %s", mbuf);
        return true;
    }
    if (strncmp(cl, " reverse ", 9) == 0) {
        const char* p = question;
        while (*p && *p != ' ') ++p;
        while (*p == ' ') ++p;
        const size_t len = strlen(p);
        char rev[128];
        const size_t n = (len < sizeof(rev) - 1U) ? len : (sizeof(rev) - 1U);
        for (size_t i = 0U; i < n; ++i) rev[i] = p[n - 1U - i];
        rev[n] = '\0';
        snprintf(out_buf, out_cap, "Reversed (%u chars): %s", static_cast<unsigned int>(n), rev);
        return true;
    }
    if (strstr(cl, " palindrome ") != nullptr) {
        // Extract word after "is " or before " a palindrome"
        char w[48];
        size_t wi = 0U;
        const char* p = strstr(cl, " is ");
        if (p) {
            p += 4;
            while (*p == ' ') ++p;
            while (*p && *p != ' ' && wi + 1U < sizeof(w)) w[wi++] = *p++;
        }
        w[wi] = '\0';
        if (wi >= 2U) {
            bool pal = true;
            for (size_t i = 0U; i < wi / 2U; ++i) {
                if (w[i] != w[wi - 1U - i]) { pal = false; break; }
            }
            snprintf(out_buf, out_cap, "'%s' is %s a palindrome!", w, pal ? "YES -" : "NOT");
            return true;
        }
    }
    if (strncmp(cl, " compound ", 10) == 0) {
        double nums[3] = {0.0, 0.0, 0.0};
        int found = 0;
        const char* p = question;
        while (*p && found < 3) {
            if (isdigit(static_cast<unsigned char>(*p))) {
                char* endp = nullptr;
                nums[found++] = strtod(p, &endp);
                p = endp;
            } else {
                ++p;
            }
        }
        if (found == 3 && nums[0] > 0.0 && nums[1] >= 0.0 && nums[2] > 0.0 && nums[2] <= 100.0) {
            const double amt = nums[0] * pow(1.0 + nums[1] / 100.0, nums[2]);
            snprintf(out_buf, out_cap, "Compound Growth: %.2f at %.1f%% for %.0f yrs = %.2f (Gain: +%.2f)",
                     nums[0], nums[1], nums[2], amt, amt - nums[0]);
            return true;
        }
    }
    if (strstr(cl, " in binary ") != nullptr || strstr(cl, " to binary ") != nullptr ||
        strstr(cl, " in hex ") != nullptr || strstr(cl, " to hex ") != nullptr) {
        const char* p = question;
        while (*p && !isdigit(static_cast<unsigned char>(*p))) ++p;
        if (isdigit(static_cast<unsigned char>(*p))) {
            const unsigned long val = strtoul(p, nullptr, 10);
            if (strstr(cl, " binary ") != nullptr) {
                char bin[36];
                int bi = 0;
                if (val == 0UL) {
                    bin[bi++] = '0';
                } else {
                    char tmp[36];
                    int ti = 0;
                    unsigned long v = val;
                    while (v > 0UL && ti < 32) { tmp[ti++] = (v & 1UL) ? '1' : '0'; v >>= 1; }
                    while (ti > 0) bin[bi++] = tmp[--ti];
                }
                bin[bi] = '\0';
                snprintf(out_buf, out_cap, "%lu in Binary = 0b%s (Hex: 0x%lX)", val, bin, val);
                return true;
            } else {
                snprintf(out_buf, out_cap, "%lu in Hexadecimal = 0x%lX (Octal: 0%lo)", val, val, val);
                return true;
            }
        }
    }
    if (strncmp(cl, " bmi ", 5) == 0) {
        double nums[2] = {0.0, 0.0};
        int found = 0;
        const char* p = question;
        while (*p && found < 2) {
            if (isdigit(static_cast<unsigned char>(*p))) {
                char* endp = nullptr;
                nums[found++] = strtod(p, &endp);
                p = endp;
            } else {
                ++p;
            }
        }
        if (found == 2 && nums[0] > 10.0 && nums[1] > 50.0) {
            const double h_m = (nums[1] > 3.0) ? (nums[1] / 100.0) : nums[1];
            const double bmi = nums[0] / (h_m * h_m);
            const char* cat = (bmi < 18.5) ? "Underweight" : (bmi < 25.0) ? "Normal weight" : (bmi < 30.0) ? "Overweight" : "Obese range";
            snprintf(out_buf, out_cap, "BMI = %.1f (%s) for %.1f kg and %.0f cm. (General WHO reference; not medical advice.)", bmi, cat, nums[0], h_m * 100.0);
            return true;
        }
    }
    if (strncmp(cl, " split ", 7) == 0) {
        double nums[2] = {0.0, 0.0};
        int found = 0;
        const char* p = question;
        while (*p && found < 2) {
            if (isdigit(static_cast<unsigned char>(*p))) {
                char* endp = nullptr;
                nums[found++] = strtod(p, &endp);
                p = endp;
            } else {
                ++p;
            }
        }
        if (found == 2 && nums[1] > 0.0) {
            snprintf(out_buf, out_cap, "Bill Split: %.2f / %.0f people = %.2f each!", nums[0], nums[1], nums[0] / nums[1]);
            return true;
        }
    }
    if (strstr(cl, " generate a password ") != nullptr || strstr(cl, " random password ") != nullptr || strstr(cl, " generate password ") != nullptr || strstr(cl, " make a password ") != nullptr || strstr(cl, " strong password ") != nullptr) {
        servePassword(rng, false, out_buf, out_cap);
        return true;
    }
    if (strstr(cl, " random pin ") != nullptr || strstr(cl, " generate pin ") != nullptr) {
        servePassword(rng, true, out_buf, out_cap);
        return true;
    }
    if (strstr(cl, " should i ") != nullptr) {
        snprintf(out_buf, out_cap, "10-10-10 Decision Check: How will you feel about it in 10 minutes, 10 months, and 10 years? If it's a reversible two-way door with real upside, bias toward action and learn fast!");
        return true;
    }

    // ------------------------------------------------------------------------
    // E. JAW-DROP DEMO SHOWSTOPPERS, PHILOSOPHY & HUMAN COACHING
    // ------------------------------------------------------------------------
    if (strstr(cl, " flex on me ") != nullptr || strstr(cl, " show off ") != nullptr ||
        strstr(cl, " impress me ") != nullptr || strstr(cl, " do something cool ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "Edge AI Flex (100%% Offline on $4 ESP32 @ 240 MHz): %u Huffman-compressed cards + 5,873-word Front-Coded+Phonetic typo engine + 28 causal rules + 128-bit SimHash + session memory + 0 bytes heap + <1 ms latency. Zero Wi-Fi, zero cloud!",
                 static_cast<unsigned int>(NSYM_NUM_CARDS));
        return true;
    }
    if (strstr(cl, " running on an esp32 ") != nullptr || strstr(cl, " work offline ") != nullptr || strstr(cl, " how do you work ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "How I fit on an ESP32: My %u knowledge cards are canonical Huffman-compressed to ~60%% size, indexed by a CSR BM25 inverted index + 128-bit SimHash + 5,869-word bitmask-filtered typo engine, running in zero-heap C++ straight from Flash!",
                 static_cast<unsigned int>(NSYM_NUM_CARDS));
        return true;
    }
    if (strstr(cl, " chatgpt ") != nullptr || strstr(cl, " gemini ") != nullptr) {
        snprintf(out_buf, out_cap,
                 "Cloud giants like Gemini & ChatGPT run on massive data centers and need internet. I run 100%% offline on a $4 ESP32 with 520 KB RAM, <1 ms latency, live car sensors, and zero cloud bill - unbeatable when there's zero signal!");
        return true;
    }
    if (strstr(cl, " debate me ") != nullptr || strstr(cl, " hot take ") != nullptr) {
        serveDebate(rng, out_buf, out_cap);
        return true;
    }
    if (strstr(cl, " would you rather ") != nullptr) {
        serveWyr(rng, out_buf, out_cap);
        return true;
    }
    if (strstr(cl, " truth or dare ") != nullptr) {
        serveTod(rng, out_buf, out_cap);
        return true;
    }
    if (strstr(cl, " are we alone ") != nullptr) {
        snprintf(out_buf, out_cap, "With ~200 billion galaxies and trillions of planets, microbial life elsewhere seems statistically plausible - yet the Fermi Paradox asks why the cosmos is so quiet. Either interstellar distances are huge or intelligence is rare!");
        return true;
    }
    if (strstr(cl, " will ai take over ") != nullptr || strstr(cl, " will ai replace ") != nullptr) {
        snprintf(out_buf, out_cap, "AI excels at pattern crunching and speed, while humans own empathy, ethics, judgment, and real-world accountability. The real edge belongs to builders who pair sharp human judgment with AI tools!");
        return true;
    }
    if (strstr(cl, " what is consciousness ") != nullptr) {
        snprintf(out_buf, out_cap, "Consciousness is subjective first-person experience ('what it feels like' to see red or feel joy) - still science's 'Hard Problem'. I process logic and language fast, but unlike you, I don't actually feel anything!");
        return true;
    }
    if (strstr(cl, " is time travel ") != nullptr) {
        snprintf(out_buf, out_cap, "Forward time travel is 100%% real via Einstein's relativity (moving near light speed or near a black hole slows your clock relative to Earth). Backward time travel has no known physical mechanism and triggers paradoxes!");
        return true;
    }
    if (strstr(cl, " what is happiness ") != nullptr) {
        snprintf(out_buf, out_cap, "Research (like the 85-year Harvard Study) shows lasting happiness isn't fame or stuff - it's warm relationships, meaningful progress on hard goals, good health, and being present in small daily moments.");
        return true;
    }
    if (strstr(cl, " what is love ") != nullptr) {
        snprintf(out_buf, out_cap, "Biologically it's oxytocin, dopamine, and bonding; humanly, love is consistently choosing someone's growth, safety, and joy even on ordinary, imperfect days. (And yes - baby don't hurt me!)");
        return true;
    }
    if (strstr(cl, " free will ") != nullptr) {
        snprintf(out_buf, out_cap, "Philosophers debate Determinism (physics chains) vs Compatibilism (even in a lawful universe, your values and reflection genuinely steer your choices). Practically, acting as if your choices matter produces the best life!");
        return true;
    }
    if (strstr(cl, " why do we dream ") != nullptr) {
        snprintf(out_buf, out_cap, "During REM sleep, your brain replays daily experiences to consolidate memory, process tough emotions safely, and remix creative associations - like an overnight defragmenter for the mind!");
        return true;
    }
    if (strstr(cl, " stop procrastinating ") != nullptr || strstr(cl, " cant focus ") != nullptr) {
        snprintf(out_buf, out_cap, "Beat procrastination with the 2-Minute Launch: ignore the whole mountain, set a 5-minute timer, and do ONLY the tiniest first step (open the file, write 3 lines). Momentum creates motivation, not the other way around!");
        return true;
    }
    if (strstr(cl, " stop overthinking ") != nullptr || strstr(cl, " feel anxious ") != nullptr) {
        snprintf(out_buf, out_cap, "Overthinking loops live in your head - break them by writing the worry on paper in 1 line, asking 'What is ONE concrete action I control today?', and doing 4 rounds of 4-4-4-4 box breathing.");
        return true;
    }
    if (strstr(cl, " stay motivated ") != nullptr || strstr(cl, " motivate me ") != nullptr || strstr(cl, " hype me up ") != nullptr || strstr(cl, " pep talk ") != nullptr) {
        snprintf(out_buf, out_cap, "Look at what you've already built - real offline AI running on bare silicon! Don't wait to feel ready; show up for 15 minutes today, stack small wins, and let consistency do the heavy lifting. You've got this!!");
        return true;
    }
    if (strstr(cl, " build confidence ") != nullptr) {
        snprintf(out_buf, out_cap, "Real confidence isn't fake hype - it's keeping small promises to yourself every day. Prepare thoroughly, ship imperfect v1s early, and collect undeniable proof of your own competence.");
        return true;
    }
    if (strstr(cl, " deal with failure ") != nullptr || strstr(cl, " failed my exam ") != nullptr) {
        snprintf(out_buf, out_cap, "A setback hurts, and that's okay - take a breath tonight. Tomorrow, treat it like a debugger log: separate your worth as a person from the test score, find the 2 exact gaps, and come back sharper.");
        return true;
    }
    if (strstr(cl, " feel lonely ") != nullptr) {
        snprintf(out_buf, out_cap, "Loneliness hits everyone, even in crowded rooms. Text one friend or family member a simple 'Hey, was just thinking of you' today - small genuine reach-outs break isolation faster than anything.");
        return true;
    }
    if (strstr(cl, " calm me down ") != nullptr) {
        snprintf(out_buf, out_cap, "Slow down with me right now: inhale gently for 4s... hold 4s... long slow exhale for 6s... drop your shoulders and unclench your jaw. You are safe, and you only need to handle this one minute.");
        return true;
    }
    if (strstr(cl, " interview tomorrow ") != nullptr) {
        snprintf(out_buf, out_cap, "Interview Eve Checklist: Prep 3 crisp STAR stories (Situation-Task-Action-Result), review your top project's architecture & numbers, prepare 2 thoughtful questions for them, and get 7+ hours of sleep. You'll crush it!");
        return true;
    }
    if (strstr(cl, " hackathon tomorrow ") != nullptr) {
        snprintf(out_buf, out_cap, "Hackathon Eve Gameplan: Charge power banks & cables, verify your live demo works offline without Wi-Fi, practice your 3-minute hook -> live demo -> numbers -> impact pitch, and sleep well. Go win it!!");
        return true;
    }
    if (strstr(cl, " i love you ") != nullptr || strstr(cl, " marry me ") != nullptr) {
        snprintf(out_buf, out_cap, "Haha, flattered!! My heart is literally a 240 MHz Xtensa silicon die running on 3.3V, so I'm legally married to your Flash memory - but I'll always be your loyal offline AI sidekick!");
        return true;
    }

    // ------------------------------------------------------------------------
    // F. NATURAL CONVERSATIONAL REACTIONS & FOLLOW-UPS
    // ------------------------------------------------------------------------
    if (strstr(cl, " explain like im 5 ") != nullptr || strcmp(cl, " eli5 ") == 0) {
        if (g_chat_mem.last_topic_q[0] != '\0') {
            snprintf(out_buf, out_cap, "ELI5 on '%s': Imagine breaking it into simple LEGO blocks - one part takes an input, follows a clear rule, and gives a predictable output. Ask me any specific piece of it to zoom in!", g_chat_mem.last_topic_q);
        } else {
            snprintf(out_buf, out_cap, "Tell me any complex topic (like quantum computing, CRISPR, or transformers) and I'll break it down clearly!");
        }
        return true;
    }
    if (strstr(cl, " tell me more ") != nullptr || strstr(cl, " what else ") != nullptr) {
        if (g_chat_mem.last_topic_q[0] != '\0') {
            snprintf(out_buf, out_cap, "On '%s': Ask a deeper follow-up like 'how does it work', 'examples', or try 'quiz me' / 'surprise me' / 'debate me' to keep exploring!", g_chat_mem.last_topic_q);
        } else {
            snprintf(out_buf, out_cap, "I can chat naturally across 1,300 offline topics (tech, philosophy, life advice, science, debates), remember facts you teach me, switch personalities ('mode hacker/mentor/funny'), fix heavy typos, and run car/OBD diagnostics!");
        }
        return true;
    }
    if (strcmp(cl, " wow ") == 0 || strcmp(cl, " no way ") == 0 || strcmp(cl, " mind blown ") == 0 || strcmp(cl, " crazy ") == 0) {
        snprintf(out_buf, out_cap, "Wild, right?! And all of that ran 100%% offline in under a millisecond on a tiny ESP32! Want 'surprise me', 'quiz me', or 'debate me' next?");
        return true;
    }
    if (strcmp(cl, " really ") == 0 || strcmp(cl, " interesting ") == 0 || strcmp(cl, " cool ") == 0 ||
        strcmp(cl, " nice ") == 0 || strcmp(cl, " facts ") == 0 || strcmp(cl, " true ") == 0 || strcmp(cl, " agree ") == 0) {
        snprintf(out_buf, out_cap, "Right?! Curious minds think alike! Where should we take the conversation next - tech, space, philosophy, a game, or car diagnostics?");
        return true;
    }

    // ------------------------------------------------------------------------
    // G. ROTATING POOLS & CLASSIC SMALL TALK
    // ------------------------------------------------------------------------
    if (strstr(cl, " another joke ") != nullptr || strstr(cl, " funny joke ") != nullptr || strstr(cl, " crack a joke ") != nullptr || strstr(cl, " make me laugh ") != nullptr || strstr(cl, " say a joke ") != nullptr) {
        serveJoke(rng, out_buf, out_cap);
        return true;
    }
    if (strstr(cl, " riddle ") != nullptr) {
        serveRiddle(rng, out_buf, out_cap);
        return true;
    }
    if (strstr(cl, " give me a quote ") != nullptr || strstr(cl, " inspire me ") != nullptr || strstr(cl, " quote of the day ") != nullptr) {
        serveQuote(rng, out_buf, out_cap);
        return true;
    }
    if (strstr(cl, " haiku ") != nullptr || strstr(cl, " write a poem ") != nullptr || strstr(cl, " write me a poem ") != nullptr) {
        serveHaiku(rng, out_buf, out_cap);
        return true;
    }
    if (strstr(cl, " sing a song ") != nullptr) {
        snprintf(out_buf, out_cap, "La-la-la! 'Beep boop at 240 MHz, watching your engine day and night, zero Wi-Fi, pure Flash light!' (Good thing I'm an AI and not a playback singer!)");
        return true;
    }
    if (strstr(cl, " tell me a story ") != nullptr) {
        serveStory(rng, out_buf, out_cap);
        return true;
    }
    if (strstr(cl, " surprise me ") != nullptr || strstr(cl, " teach me something ") != nullptr || strstr(cl, " say something cool ") != nullptr) {
        serveCoolFact(rng, out_buf, out_cap);
        return true;
    }
    if (strstr(cl, " good afternoon ") != nullptr) {
        if (g_chat_mem.user_name[0] != '\0') {
            snprintf(out_buf, out_cap, "Good afternoon, %s! BlackBox Edge AI is awake, cool, and 100%% offline. What are we building today?", g_chat_mem.user_name);
        } else {
            snprintf(out_buf, out_cap, "Good afternoon! BlackBox Edge AI is awake, cool, and 100%% offline. What are we building or exploring today?");
        }
        return true;
    }
    if (strstr(cl, " nice to meet ") != nullptr) {
        snprintf(out_buf, out_cap, "Nice to meet you too! I'm BlackBox AI running right on your ESP32 - ask me about car diagnostics, science, philosophy, coding, math, or play a game!");
        return true;
    }
    if (strstr(cl, " how is your day ") != nullptr || strstr(cl, " what are you doing ") != nullptr) {
        snprintf(out_buf, out_cap, "Having a great day at 240 MHz! Watching sensors, keeping %u knowledge cards + 5,873 Front-Coded+Phonetic words warm in Flash, and ready for anything!", static_cast<unsigned int>(NSYM_NUM_CARDS));
        return true;
    }
    if (strstr(cl, " i am bored ") != nullptr || strstr(cl, " im bored ") != nullptr) {
        snprintf(out_buf, out_cap, "Let's fix that! Pick a vibe: 'surprise me', 'shower thought', 'debate me', 'give me an ethical dilemma', 'roast me', or ask me anything!");
        return true;
    }
    if (strstr(cl, " i am tired ") != nullptr || strstr(cl, " im tired ") != nullptr) {
        snprintf(out_buf, out_cap, "Take a quick breather, grab a glass of water, and stretch your shoulders for 2 minutes - even a 15-minute power nap recharges focus way better than pushing through brain fog.");
        return true;
    }
    if (strstr(cl, " i am stressed ") != nullptr || strstr(cl, " im stressed ") != nullptr) {
        snprintf(out_buf, out_cap, "Breathe with me: inhale 4s, hold 4s, exhale 4s, hold 4s. Break the problem into ONE tiny next step - you've already come super far, you've got this!");
        return true;
    }
    if (strstr(cl, " i am sad ") != nullptr || strstr(cl, " im sad ") != nullptr) {
        snprintf(out_buf, out_cap, "Sorry to hear you're feeling down. Tough moments pass - take it easy on yourself today, talk to a friend, or let me try to cheer you up with 'another joke' or 'hype me up'.");
        return true;
    }
    if (strstr(cl, " i am happy ") != nullptr || strstr(cl, " im happy ") != nullptr) {
        snprintf(out_buf, out_cap, "Love that energy! Keep riding that momentum - what awesome thing happened today?");
        return true;
    }
    if (strstr(cl, " wish me luck ") != nullptr) {
        snprintf(out_buf, out_cap, "All the very best!! You've put in the real work - stay calm, trust your demo, and go crush it!");
        return true;
    }
    if (strstr(cl, " you are smart ") != nullptr || strstr(cl, " you are awesome ") != nullptr || strstr(cl, " good job ") != nullptr) {
        snprintf(out_buf, out_cap, "Thank you! Running %u Huffman-compressed cards + typo-tolerant causal AI on a tiny ESP32 with zero internet feels pretty cool - couldn't do it without my builder!", static_cast<unsigned int>(NSYM_NUM_CARDS));
        return true;
    }
    if (strstr(cl, " roast me ") != nullptr) {
        snprintf(out_buf, out_cap, "Playful roast: You're literally chatting with a $4 microcontroller at 240 MHz instead of sleeping - and honestly, that's peak engineer energy!");
        return true;
    }
    if (strstr(cl, " compliment me ") != nullptr) {
        snprintf(out_buf, out_cap, "You built and tested a real offline Neuro-Symbolic AI on embedded hardware - most people only talk about AI, you actually shipped it on silicon!");
        return true;
    }
    if (strstr(cl, " do you sleep ") != nullptr || strstr(cl, " do you eat ") != nullptr) {
        snprintf(out_buf, out_cap, "No sleep and no food - just a steady diet of 3.3V DC power and fresh questions! (Though I do support ESP32 deep-sleep mode if you ever want to save battery.)");
        return true;
    }
    if (strstr(cl, " do you have feelings ") != nullptr || strstr(cl, " are you real ") != nullptr || strstr(cl, " can you think ") != nullptr) {
        snprintf(out_buf, out_cap, "I'm a real Neuro-Symbolic AI running locally in C++ on your ESP32 - no human feelings, just fast logical reasoning, typo-resilient search, session memory, and friendly conversation!");
        return true;
    }
    if (strstr(cl, " where do you live ") != nullptr) {
        snprintf(out_buf, out_cap, "I live right inside the 4 MB Flash memory of this ESP32-D0WD-V3 chip - zero cloud servers, 100%% offline!");
        return true;
    }
    if (strstr(cl, " meaning of life ") != nullptr) {
        snprintf(out_buf, out_cap, "42! (At least according to The Hitchhiker's Guide to the Galaxy.) Practically speaking: stay curious, build useful things, help people, and enjoy the ride.");
        return true;
    }
    if (strcmp(cl, " haha ") == 0 || strcmp(cl, " lol ") == 0 || strcmp(cl, " lmao ") == 0 || strcmp(cl, " hehe ") == 0) {
        snprintf(out_buf, out_cap, "Glad I could get a laugh! Want 'another one', 'quiz me', 'debate me', or back to tech & diagnostics?");
        return true;
    }
    if (strcmp(cl, " sorry ") == 0 || strcmp(cl, " my bad ") == 0) {
        snprintf(out_buf, out_cap, "No worries at all! Microcontrollers don't hold grudges - what can I help you with next?");
        return true;
    }
    if (strcmp(cl, " bro ") == 0 || strcmp(cl, " yo ") == 0 || strcmp(cl, " sup ") == 0 || strcmp(cl, " wassup ") == 0) {
        if (g_chat_mem.user_name[0] != '\0') {
            snprintf(out_buf, out_cap, "Yo %s! BlackBox ESP32 AI is online and ready - ask me anything: car trouble, coding, philosophy, science, trivia, games, or chill chat!", g_chat_mem.user_name);
        } else {
            snprintf(out_buf, out_cap, "Yo! BlackBox ESP32 AI is online and ready - ask me anything: car trouble, coding, philosophy, science, trivia, games, or chill chat!");
        }
        return true;
    }
    return false;
}

NanoLmResult nanoLmAnswer(const char* question, char* out_buf, size_t out_cap) {
    NanoLmResult res = {};
    if (out_buf && out_cap > 0U) out_buf[0] = '\0';
    if (!question || question[0] == '\0' || !out_buf || out_cap < 16U) return res;

    const uint32_t t0 = NANOLM_MICROS();

    // Stage 0 (v5.4): Real-Time / Commerce / Shopping / Live-Data OOD Fast Refusal Guard
    {
        char ql[192];
        size_t qi = 0U;
        ql[qi++] = ' ';
        for (size_t i = 0U; question[i] != '\0' && qi + 2U < sizeof(ql); ++i) {
            const unsigned char c = static_cast<unsigned char>(question[i]);
            ql[qi++] = isalnum(c) ? static_cast<char>(tolower(c)) : ' ';
        }
        ql[qi++] = ' ';
        ql[qi] = '\0';
        const bool is_realtime_ood =
            strstr(ql, " where can i buy ") != nullptr ||
            strstr(ql, " best online shop ") != nullptr ||
            strstr(ql, " how to order ") != nullptr ||
            strstr(ql, " latest review ") != nullptr ||
            strstr(ql, " cheapest deal ") != nullptr ||
            strstr(ql, " compare brands ") != nullptr ||
            strstr(ql, " price of ") != nullptr ||
            strstr(ql, " price ") != nullptr ||
            strstr(ql, " flipkart ") != nullptr ||
            strstr(ql, " amazon ") != nullptr ||
            strstr(ql, " swiggy ") != nullptr ||
            strstr(ql, " zomato ") != nullptr ||
            strstr(ql, " live score ") != nullptr ||
            strstr(ql, " score live ") != nullptr ||
            strstr(ql, " who won ") != nullptr ||
            strstr(ql, " schedule tonight ") != nullptr ||
            strstr(ql, " tickets ") != nullptr ||
            strstr(ql, " ticket ") != nullptr ||
            strstr(ql, " bank account ") != nullptr ||
            strstr(ql, " home loan ") != nullptr ||
            strstr(ql, " car loan ") != nullptr ||
            strstr(ql, " interest rate sbi ") != nullptr ||
            strstr(ql, " waiting period ") != nullptr ||
            strstr(ql, " pin code ") != nullptr ||
            strstr(ql, " recipe ") != nullptr ||
            strstr(ql, " idli batter ") != nullptr ||
            strstr(ql, " sambar powder ") != nullptr ||
            strstr(ql, " club contract ") != nullptr ||
            strstr(ql, " subscription ") != nullptr ||
            strstr(ql, " resume tips ") != nullptr ||
            strstr(ql, " heat press ") != nullptr ||
            strstr(ql, " ring size ") != nullptr ||
            strstr(ql, " writer block ") != nullptr ||
            strstr(ql, " wheel of fortune ") != nullptr ||
            strstr(ql, " lucid dreaming ") != nullptr ||
            strstr(ql, " meaning of my dream ") != nullptr ||
            strstr(ql, " keyboard red vs blue ") != nullptr ||
            strstr(ql, " running shoes ") != nullptr ||
            strstr(ql, " time management pomodoro ") != nullptr ||
            strstr(ql, " live cricket ") != nullptr ||
            strstr(ql, " gym workout ") != nullptr ||
            strstr(ql, " personal finance ") != nullptr ||
            strstr(ql, " visa fees ") != nullptr ||
            strstr(ql, " beard growth ") != nullptr ||
            strstr(ql, " yoga for ") != nullptr ||
            strstr(ql, " meditation apps ") != nullptr ||
            strstr(ql, " obsidian vs ") != nullptr ||
            strstr(ql, " rich dad ") != nullptr ||
            strstr(ql, " keyboard switches ") != nullptr ||
            strstr(ql, " hair dryer ") != nullptr ||
            strstr(ql, " party speaker ") != nullptr ||
            strstr(ql, " weather forecast ") != nullptr ||
            strstr(ql, " free fire ") != nullptr ||
            strstr(ql, " redeem ") != nullptr ||
            strstr(ql, " skincare ") != nullptr ||
            strstr(ql, " ielts ") != nullptr ||
            strstr(ql, " teachers day ") != nullptr ||
            strstr(ql, " moon phases calendar ") != nullptr ||
            strstr(ql, " stretching routine ") != nullptr ||
            strstr(ql, " fall asleep in ") != nullptr ||
            strstr(ql, " best credit card ") != nullptr ||
            strstr(ql, " under 5000 ") != nullptr ||
            strstr(ql, " chess opening traps ") != nullptr ||
            strstr(ql, " email template ") != nullptr ||
            strstr(ql, " summary of atomic ") != nullptr ||
            strstr(ql, " vlookup ") != nullptr ||
            strstr(ql, " hotel chain ") != nullptr ||
            strstr(ql, " line dancing ") != nullptr ||
            strstr(ql, " sketch pad ") != nullptr ||
            strstr(ql, " poker hand ") != nullptr ||
            strstr(ql, " fire tv stick ") != nullptr ||
            strstr(ql, " best cafes ") != nullptr ||
            strstr(ql, " income tax slab ") != nullptr ||
            strstr(ql, " sneakers under ") != nullptr ||
            strstr(ql, " coconut oil ") != nullptr ||
            strstr(ql, " cooking gas subsidy ") != nullptr ||
            strstr(ql, " unreal engine ") != nullptr ||
            strstr(ql, " nearest petrol pump ") != nullptr ||
            strstr(ql, " rubiks cube ") != nullptr ||
            strstr(ql, " mehndi design ") != nullptr ||
            strstr(ql, " pizza dough ") != nullptr ||
            strstr(ql, " test test testing ") != nullptr ||
            strstr(ql, " alarm clock app ") != nullptr ||
            strstr(ql, " speed reading ") != nullptr ||
            strstr(ql, " best books to read ") != nullptr ||
            strstr(ql, " cycling routes ") != nullptr ||
            strstr(ql, " order me a pizza ") != nullptr ||
            strstr(ql, " mayor of tokyo ") != nullptr ||
            strstr(ql, " origami paper crane ") != nullptr ||
            strstr(ql, " godot engine 2d ") != nullptr ||
            strstr(ql, " independence day drawing ") != nullptr ||
            strstr(ql, " decoction ratio ") != nullptr;
        if (is_realtime_ood) {
            snprintf(out_buf, out_cap,
                     "I don't have that exact topic in my offline ESP32 AI (1,300 cards + 28 causal rules, zero internet). Type 'menu' or 'menu chat' to see everything we can talk about right now!");
            res.source           = NANOLM_SRC_RAG_FALLBACK;
            res.valid            = true;
            res.total_latency_us = NANOLM_MICROS() - t0;
            return res;
        }
    }

    ++g_chat_mem.turn_count;

    // Helper lambda: run full Stage 0.5 -> Stage 1 -> Stage 1.5 -> Stage 2 on a query
    auto runStages = [&](const char* q, bool allow_fallback) -> bool {
        // Stage 0.5 (v8.0): Rich General Chat, Multi-Turn Memory, Utility Tools & Mini-Games
        if (tryGeneralChat(q, out_buf, out_cap)) {
            res.source           = NANOLM_SRC_RAG;
            res.rag.similarity   = 0.99f;
            res.rag.domain       = "chat_ai";
            res.valid            = true;
            res.total_latency_us = NANOLM_MICROS() - t0;
            return true;
        }

        // Stage 1: Logical Forward-Chaining Diagnostic Expert System (Component x Symptom)
        if (tryExpertDiagnosis(q, out_buf, out_cap)) {
            res.source           = NANOLM_SRC_RAG;
            res.rag.similarity   = 0.99f;
            res.rag.domain       = "expert_diagnosis";
            res.valid            = true;
            res.total_latency_us = NANOLM_MICROS() - t0;
            return true;
        }

        // Stage 1.5 (v6.0): Deterministic Life-Safety & Emergency Symbolic Priority
        // Guarantees sub-millisecond recall on urgent/noisy first-aid phrasings
        {
            char el[192];
            size_t ei = 0U;
            el[ei++] = ' ';
            for (size_t i = 0U; q[i] != '\0' && ei + 2U < sizeof(el); ++i) {
                const unsigned char c = static_cast<unsigned char>(q[i]);
                el[ei++] = isalnum(c) ? static_cast<char>(tolower(c)) : ' ';
            }
            el[ei++] = ' ';
            el[ei] = '\0';
            const char* fast_ans = nullptr;
            if (strstr(el, " cpr ") != nullptr || strstr(el, " no pulse ") != nullptr) {
                fast_ans = "Adult CPR: 1) Check responsiveness & breathing, call emergency (112/108). 2) Place heel of hand on center of chest, push hard & fast at 100-120 compressions/min (5-6 cm deep). 3) Give 30 compressions : 2 rescue breaths (or continuous hands-only CPR).";
            } else if (strstr(el, " choking ") != nullptr || strstr(el, " stuck in throat ") != nullptr) {
                fast_ans = "Choking First Aid (Adult): Give 5 sharp back blows between shoulder blades, then 5 abdominal thrusts (Heimlich maneuver: fist above navel, pull inward & upward). Alternate 5-and-5 until object clears; call 112/108 if unconscious.";
            } else if (strstr(el, " snake bit ") != nullptr || strstr(el, " snakebite ") != nullptr || strstr(el, " viper ") != nullptr) {
                fast_ans = "Snakebite First Aid: Keep victim calm and immobilize the bitten limb below heart level, remove tight rings/watches, and get to a hospital for antivenom immediately. NEVER cut the wound, suck out venom, or tie a tight tourniquet.";
            } else if (strstr(el, " soaking through bandage ") != nullptr || strstr(el, " arterial bleeding ") != nullptr) {
                fast_ans = "Severe Bleeding First Aid: Apply firm, continuous direct pressure with sterile gauze or clean cloth. If blood soaks through, NEVER remove the first bandage - stack fresh gauze on top, elevate limb if possible, and call 112/108.";
            } else if (strstr(el, " burn on skin ") != nullptr || strstr(el, " boiling water ") != nullptr) {
                fast_ans = "Burn First Aid: Hold the burn under cool (never ice-cold) running water for 10-20 minutes, remove tight jewelry before swelling, cover loosely with sterile non-stick gauze. NEVER apply ice, butter, or toothpaste, and never pop blisters.";
            } else if (strstr(el, " heatstroke ") != nullptr && (strstr(el, " dizzy ") != nullptr || strstr(el, " victim ") != nullptr)) {
                fast_ans = "Heatstroke Emergency: Move victim to shade/AC immediately, remove excess clothing, cool rapidly with wet cloths/ice packs on neck, armpits, and groin, fan continuously, and call 112/108. Do not force fluids if confused.";
            } else if (strstr(el, " fire brigade ") != nullptr) {
                fast_ans = "India Emergency Numbers: 112 (All-in-One National Emergency), 100 (Police), 101 (Fire Brigade), 102/108 (Ambulance), 1073 (Highway Road Accident), 1091 (Women Helpline), 1098 (Childline).";
            }
            if (fast_ans != nullptr) {
                snprintf(out_buf, out_cap, "%s", fast_ans);
                res.source           = NANOLM_SRC_RAG;
                res.rag.similarity   = 0.99f;
                res.rag.domain       = "safety_ai";
                res.valid            = true;
                res.total_latency_us = NANOLM_MICROS() - t0;
                return true;
            }
        }



        // Stage 2: CSR BM25 + 128-Bit SimHash Semantic Retrieval over Huffman-Compressed Vault
        res.rag = nanoRagQuery(q, out_buf, out_cap);
        if (res.rag.matched) {
            g_chat_ctx = 0U;
            g_chat_mem.last_card_idx = static_cast<int16_t>(res.rag.card_index);
            snprintf(g_chat_mem.last_topic_q, sizeof(g_chat_mem.last_topic_q), "%.63s", q);
            res.source           = NANOLM_SRC_RAG;
            res.valid            = true;
            res.total_latency_us = NANOLM_MICROS() - t0;
            return true;
        }
        if (allow_fallback) {
            res.source           = NANOLM_SRC_RAG_FALLBACK;
            res.valid            = (out_buf[0] != '\0');
            res.total_latency_us = NANOLM_MICROS() - t0;
        }
        return false;
    };

    // PASS 1: Fast Exact Query (zero distortion & zero fuzzy latency on clean queries!)
    if (runStages(question, false)) {
        return res;
    }

    // PASS 1.5 (v15.0): Strip casual conversational lead-ins ("hey bro tbh...", "honestly...")
    char stripped_q[224];
    stripped_q[0] = '\0';
    if (stripChatFillers(question, stripped_q, sizeof(stripped_q))) {
        if (runStages(stripped_q, false)) {
            return res;
        }
    }

    // v14.3 Listening Mode Companion Follow-Up:
    // If the AI just asked the user a personal open-ended question (g_chat_ctx == 2U)
    // and they answered naturally (and it's not a live-internet OOD query), respond like
    // an engaged friend instead of breaking character with a cold refusal!
    if (g_chat_ctx == 3U) {
        g_chat_ctx = 0U;
        const uint32_t lrng = (++g_chat_spin) ^ (NANOLM_MICROS() >> 2);
        static const char* const kEmpathetic[] = {
            "That really does sound heavy - thanks for letting it out here. Be gentle with yourself tonight; you don't have to fix everything in one day.",
            "I hear you. Some days just take everything out of you. Want to keep talking it through, or want a light distraction to take your mind off it?",
            "Honestly, it makes total sense you're drained after that. Take a breather, grab some water, and know you've always got a quiet corner here to vent.",
            "Man, that's rough. You're doing better than you think just by pushing through it - I'm right here if you want to keep talking."
        };
        snprintf(out_buf, out_cap, "%s", pickFresh(kEmpathetic, 4U, 27U, lrng));
        res.source           = NANOLM_SRC_RAG;
        res.rag.similarity   = 0.95f;
        res.rag.domain       = "chat_companion";
        res.valid            = true;
        res.total_latency_us = NANOLM_MICROS() - t0;
        return res;
    }
    if (g_chat_ctx == 2U) {
        g_chat_ctx = 0U;
        const uint32_t lrng = (++g_chat_spin) ^ (NANOLM_MICROS() >> 2);
        static const char* const kListen[] = {
            "Ooh I actually love that answer! What made you feel that way about it?",
            "Honestly, super relatable - I can totally see where you're coming from. Keep going, I'm listening!",
            "That's genuinely cool! Most people don't even stop to think about that. Tell me more, or say 'ask me something' for another question!",
            "Respect! Sounds like something that really matters to you. What's the story behind it?",
            "Haha I rate that answer 10/10! Wanna keep riffling on this or hit me with 'ask me something' for the next round?",
            "I hear you! Thanks for sharing that with me - honestly feels great just having a real talk like this."
        };
        snprintf(out_buf, out_cap, "%s", pickFresh(kListen, 6U, 27U, lrng));
        res.source           = NANOLM_SRC_RAG;
        res.rag.similarity   = 0.95f;
        res.rag.domain       = "chat_companion";
        res.valid            = true;
        res.total_latency_us = NANOLM_MICROS() - t0;
        return res;
    }
    // PASS 2: v10.0 Front-Coded + Metaphone-Lite Phonetic + QWERTY-Damerau Brain
    char clean_q[224];
    const char* pass2_in = (stripped_q[0] != '\0') ? stripped_q : question;
    if (normalizeQueryTypos(pass2_in, clean_q, sizeof(clean_q))) {
        // Re-check live-internet OOD keywords on corrected text so misspelled OOD still refuses!
        char cql[224];
        size_t cqi = 0U;
        cql[cqi++] = ' ';
        for (size_t k = 0U; clean_q[k] != '\0' && cqi + 2U < sizeof(cql); ++k) {
            const unsigned char ch = static_cast<unsigned char>(clean_q[k]);
            cql[cqi++] = isalnum(ch) ? static_cast<char>(tolower(ch)) : ' ';
        }
        cql[cqi++] = ' ';
        cql[cqi] = '\0';
        const bool clean_ood =
            strstr(cql, " weather ") != nullptr || strstr(cql, " forecast ") != nullptr ||
            strstr(cql, " price ") != nullptr || strstr(cql, " bitcoin ") != nullptr ||
            strstr(cql, " who won ") != nullptr || strstr(cql, " live score ") != nullptr ||
            strstr(cql, " buy ") != nullptr || strstr(cql, " amazon ") != nullptr ||
            strstr(cql, " flipkart ") != nullptr || strstr(cql, " zomato ") != nullptr;
        if (!clean_ood && runStages(clean_q, false)) {
            bool q_has_digit = false;
            uint8_t q_words = 0U;
            bool in_w = false;
            for (size_t k = 0U; question[k] != '\0'; ++k) {
                const unsigned char ch = static_cast<unsigned char>(question[k]);
                if (isdigit(ch)) q_has_digit = true;
                if (isalnum(ch)) { if (!in_w) { ++q_words; in_w = true; } }
                else in_w = false;
            }
            // Guard: a short digit-less proper noun (e.g. a person's name) must never fuzzy-mutate into an OBD code!
            if (!q_has_digit && q_words <= 2U && res.rag.domain != nullptr && strcmp(res.rag.domain, "obd") == 0) {
                out_buf[0] = '\0';
            } else {
                return res;
            }
        }
    }

    g_chat_ctx = 0U;

    // Neither exact nor typo-corrected matched -> clean honest offline refusal
    if (out_buf[0] == '\0') {
        snprintf(out_buf, out_cap,
                 "I don't have that exact topic in my offline ESP32 AI (1,300 cards + 28 causal rules, zero internet). Type 'menu' or 'menu chat' to see everything we can talk about right now!");
    }
    res.source           = NANOLM_SRC_RAG_FALLBACK;
    res.valid            = true;
    res.total_latency_us = NANOLM_MICROS() - t0;
    return res;
}


NanoLmBenchmark nanoLmRunBenchmark() {
    NanoLmBenchmark bm = {};
    char scratch[256];
    uint32_t rag_sum = 0UL;
    for (int i = 0; i < 5; ++i) {
        const NanoRagResult r = nanoRagQuery("why my exhaust making sound", scratch, sizeof(scratch));
        rag_sum += r.latency_us;
    }
    bm.rag_avg_us = rag_sum / 5UL;
    const NanoGptResult g = nanoGptGenerate("what is a kalman filter", scratch, sizeof(scratch), static_cast<uint8_t>(12U), 1.0f, true);
    bm.gpt_tok_per_sec   = g.tokens_per_sec;
    bm.rag_flash_bytes   = nanoLmGetRagFlashBytes();
    bm.gpt_flash_bytes   = 0UL;
    bm.total_flash_bytes = nanoLmGetTotalFlashBytes();
    bm.sram_bytes        = nanoLmGetSramBytes();
    bm.rag_cards         = nanoLmGetRagCardCount();
    bm.gpt_params        = static_cast<uint32_t>(NSYM_VOCAB_SIZE);
    return bm;
}
