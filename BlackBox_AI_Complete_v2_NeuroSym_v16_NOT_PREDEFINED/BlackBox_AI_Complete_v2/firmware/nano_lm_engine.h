#ifndef NANO_LM_ENGINE_H
#define NANO_LM_ENGINE_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

// ============================================================================
// BLACKBOX-NANOLM — 100% Offline On-Chip Neural Language Engine (ESP32)
//
// Two complementary open-source neural models trained from scratch (zero
// external downloads, zero heap allocation, Flash-resident INT8 weights):
//   1. NanoEmbed-RAG : 512 -> 128 -> 64 INT8 Contrastive Bi-Encoder +
//                      BPE-128 + Canonical Huffman Knowledge Vault (1,300+ cards, 24-bit CSR postings)
//   2. NanoGPT-MQA   : 4-Layer Pre-RMSNorm Multi-Query Causal Transformer
//                      (V=512 Byte-Level BPE, d_model=128, H=4, KV=1, d_ff=256)
//                      with per-row INT8 weights and quantized INT8 KV-cache
// ============================================================================

enum NanoLmSource : uint8_t {
    NANOLM_SRC_NONE = 0,
    NANOLM_SRC_RAG,
    NANOLM_SRC_GPT,
    NANOLM_SRC_RAG_FALLBACK
};

struct NanoRagResult {
    bool        matched;
    uint16_t    card_index;
    float       similarity;
    const char* domain;
    const char* cid;
    uint32_t    latency_us;
};

struct NanoGptResult {
    bool     success;
    uint16_t prompt_tokens;
    uint16_t generated_tokens;
    bool     hit_eos;
    uint32_t latency_us;
    float    tokens_per_sec;
};

struct NanoLmResult {
    NanoLmSource  source;
    bool          valid;
    NanoRagResult rag;
    NanoGptResult gpt;
    uint32_t      total_latency_us;
};

struct NanoLmBenchmark {
    uint32_t rag_avg_us;
    uint32_t gpt_ms_per_tok;
    float    gpt_tok_per_sec;
    uint32_t rag_flash_bytes;
    uint32_t gpt_flash_bytes;
    uint32_t total_flash_bytes;
    uint32_t sram_bytes;
    uint16_t rag_cards;
    uint32_t gpt_params;
};

// Recommended semantic confidence threshold for NanoEmbed-RAG hits
static constexpr float NANOLM_RAG_CONF_THRESHOLD     = 0.48f;
static constexpr float NANOLM_RAG_FALLBACK_THRESHOLD = 0.36f;

// Query NanoEmbed-RAG bi-encoder and decompress best matching card into out_buf
NanoRagResult nanoRagQuery(const char* question, char* out_buf, size_t out_cap);

// Run NanoGPT-MQA autoregressive INT8 Transformer generation
//   prompt         : formatted prompt (e.g. "Q: what is quantization\nA:")
//   max_new_tokens : max tokens to generate (0 = auto up to SEQ_LEN - prompt_len)
//   rep_penalty    : 1.0f = pure greedy, 1.15f = gentle anti-repetition
//   clean_trim     : true = trim incomplete trailing word if stopped without EOS
NanoGptResult nanoGptGenerate(const char* prompt,
                              char* out_buf,
                              size_t out_cap,
                              uint8_t max_new_tokens = 0U,
                              float rep_penalty = 1.15f,
                              bool clean_trim = true);

// Hybrid orchestrator: NanoEmbed-RAG (high-confidence) -> NanoGPT-MQA fallback
NanoLmResult nanoLmAnswer(const char* question, char* out_buf, size_t out_cap);

// Live on-device speed & footprint benchmark
NanoLmBenchmark nanoLmRunBenchmark();

// Exact Flash (.rodata) & SRAM (.bss) footprints
uint32_t nanoLmGetRagFlashBytes();
uint32_t nanoLmGetGptFlashBytes();
uint32_t nanoLmGetTotalFlashBytes();
uint32_t nanoLmGetSramBytes();
uint16_t nanoLmGetRagCardCount();

#endif // NANO_LM_ENGINE_H
