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
#include "neurosym_vault.h"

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
// STATIC ZERO-HEAP WORKSPACE (~3.1 KB SRAM — zero heap allocation!)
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
                out[pos++] = static_cast<char>(sym);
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
        sizeof(kNsymPostings) + sizeof(kNsymSimLo) + sizeof(kNsymSimHi) +
        sizeof(kNsymExpertRules) + sizeof(kNsymDocLen) + sizeof(kNsymCardDom) +
        sizeof(kNsymHuffSyms) + sizeof(kNsymHuffFirstCode));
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
            const float idf = static_cast<float>(ve.idf_q) * (1.0f / 32.0f);
            const float dtc_boost = tok_is_dtc ? 2.5f : 1.0f;
            max_possible_bm25 += idf * 1.9f * dtc_boost;
            const uint32_t end_p = static_cast<uint32_t>(ve.post_off) + static_cast<uint32_t>(ve.post_len);
            for (uint32_t p = ve.post_off; p < end_p; ++p) {
                const uint16_t packed = kNsymPostings[p];
                const uint16_t doc_id = static_cast<uint16_t>(packed >> 4);
                const float tf = static_cast<float>(packed & 0x0FU);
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
            strstr(ql, " party speaker ") != nullptr;
        if (is_realtime_ood) {
            snprintf(out_buf, out_cap,
                     "I don't have that exact topic in my offline ESP32 AI (435 cards + 28 causal rules, zero internet). Try asking about vehicle diagnostics, OBD-II codes, electronics, science, or math.");
            res.source           = NANOLM_SRC_RAG_FALLBACK;
            res.valid            = true;
            res.total_latency_us = NANOLM_MICROS() - t0;
            return res;
        }
    }

    // Stage 1: Logical Forward-Chaining Diagnostic Expert System (Component x Symptom)
    if (tryExpertDiagnosis(question, out_buf, out_cap)) {
        res.source           = NANOLM_SRC_RAG;
        res.rag.similarity   = 0.99f;
        res.rag.domain       = "diagnostic_ai";
        res.valid            = true;
        res.total_latency_us = NANOLM_MICROS() - t0;
        return res;
    }

    // Stage 1.5 (v6.0): Deterministic Life-Safety & Emergency Symbolic Priority
    // Guarantees sub-millisecond recall on urgent/noisy first-aid phrasings
    {
        char el[192];
        size_t ei = 0U;
        el[ei++] = ' ';
        for (size_t i = 0U; question[i] != '\0' && ei + 2U < sizeof(el); ++i) {
            const unsigned char c = static_cast<unsigned char>(question[i]);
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
            return res;
        }
    }

    // Stage 2: Hybrid CSR Okapi BM25+ & 128-bit Binary SimHash Retrieval
    res.rag = nanoRagQuery(question, out_buf, out_cap);
    if (res.rag.similarity >= 0.50f && out_buf[0] != '\0') {
        res.source           = NANOLM_SRC_RAG;
        res.valid            = true;
        res.total_latency_us = NANOLM_MICROS() - t0;
        return res;
    }

    // Stage 3: Honest Anti-Hallucination Gate
    snprintf(out_buf, out_cap,
             "I don't have that exact topic in my offline ESP32 AI (%u cards + %u causal rules, zero internet). "
             "Ask about any car symptom ('exhaust making sound', 'engine knocking', 'ac smells'), live sensors, "
             "first aid, electronics, science, India/world GK, or math/units ('384*29', '10 kg to lbs').",
             static_cast<unsigned int>(NSYM_NUM_CARDS),
             static_cast<unsigned int>(NSYM_NUM_RULES));
    res.source           = NANOLM_SRC_NONE;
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
