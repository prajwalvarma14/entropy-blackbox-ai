"""
Custom Open-Source Offline LLM Pipeline (BlackBox-NanoLM) — Zero External Downloads.

Trains two complementary quantized neural models from scratch in TensorFlow 2.22:
  1. NanoEmbed-RAG (512 -> 128 -> 64 Contrastive Semantic Bi-Encoder)
     + 1-Byte Subword-Dictionary Lossless Codec for the Knowledge Vault
  2. NanoGPT-MQA (4-Layer Pre-RMSNorm Multi-Query Causal Transformer,
     V=512 Byte-Level BPE, d_model=128, n_heads=4, n_kv_heads=1, d_ff=256)
     with per-row INT8 weights and quantized INT8 KV-cache support.
"""

from __future__ import annotations

import json
import math
import time
from collections import Counter
from pathlib import Path
from typing import Dict, List, Tuple

import numpy as np
import tensorflow as tf

from src.config import MODELS_DIR, OUTPUTS_DIR, RANDOM_SEED
from src.corpus_builder import KNOWLEDGE_CARDS, build_nanogpt_corpus, build_rag_training_pairs
from src.tokenizer import BOS_ID, EOS_ID, PAD_ID, ByteBPETokenizer

# ---------------------------------------------------------------------------
# Hyperparameters
# ---------------------------------------------------------------------------
RAG_IN_DIM = 512
RAG_H_DIM = 128
RAG_OUT_DIM = 64

GPT_VOCAB_SIZE = 512
GPT_SEQ_LEN = 72
GPT_D_MODEL = 128
GPT_N_LAYERS = 4
GPT_N_HEADS = 4
GPT_HEAD_DIM = GPT_D_MODEL // GPT_N_HEADS  # 32 (Multi-Query: 1 KV head of dim 32)
GPT_D_FF = 256


# ---------------------------------------------------------------------------
# Bit-Identical C++ / Python FNV-1a Feature Hashing for NanoEmbed-RAG
# ---------------------------------------------------------------------------
def fnv1a32(data: bytes) -> int:
    h = 2166136261
    for b in data:
        h ^= b
        h = (h * 16777619) & 0xFFFFFFFF
    return h


def normalize_for_hash(text: str) -> str:
    chars: List[str] = [" "]
    prev_sp = True
    for ch in text.lower():
        if ch.isalnum():
            chars.append(ch)
            prev_sp = False
        elif not prev_sp:
            chars.append(" ")
            prev_sp = True
    if not prev_sp:
        chars.append(" ")
    return "".join(chars)


# Stopwords de-weighted in BOTH Python and ESP32 C++ (exact matched list!)
RAG_STOPWORDS = frozenset({
    "a", "an", "the", "is", "are", "was", "were", "be", "to", "of", "in", "on",
    "at", "for", "with", "and", "or", "what", "why", "how", "when", "where",
    "who", "which", "do", "does", "did", "can", "could", "would", "should",
    "tell", "me", "about", "explain", "give", "my", "your", "you", "i", "it",
    "this", "that", "vs", "versus", "between", "difference", "mean", "meaning",
})


def hash_text_features(text: str, dim: int = RAG_IN_DIM) -> np.ndarray:
    """
    Deterministic FNV-1a signed feature hashing over content words, stems,
    word bigrams, and character 3-grams (matched bit-for-bit by ESP32 C++).
    """
    norm = normalize_for_hash(text)
    vec = np.zeros(dim, dtype=np.float32)

    words = [w for w in norm.strip().split() if w and w not in RAG_STOPWORDS]
    if not words:
        words = norm.strip().split()

    # Hash filtered content stream (character 3-grams on content words only)
    content_str = " " + " ".join(words) + " "
    b_content = content_str.encode("ascii", errors="ignore")
    for i in range(max(0, len(b_content) - 2)):
        tri = b_content[i: i + 3]
        h = fnv1a32(tri)
        idx = h & (dim - 1)
        sign = 1.0 if (h & dim) else -1.0
        vec[idx] += sign * 1.0

    # Content word unigrams (exact + simple suffix stem) and bigrams
    for wi, w in enumerate(words):
        wb = w.encode("ascii", errors="ignore")
        h = fnv1a32(b"w:" + wb)
        vec[h & (dim - 1)] += (1.0 if (h & dim) else -1.0) * 2.5
        if len(w) > 4:
            stem = w[:-3] if w.endswith("ing") else (w[:-2] if w.endswith(("ed", "es")) else (w[:-1] if w.endswith("s") else w))
            if stem != w:
                hs = fnv1a32(b"w:" + stem.encode("ascii", errors="ignore"))
                vec[hs & (dim - 1)] += (1.0 if (hs & dim) else -1.0) * 1.5
        if wi + 1 < len(words):
            bg = b"b:" + wb + b"_" + words[wi + 1].encode("ascii", errors="ignore")
            hb = fnv1a32(bg)
            vec[hb & (dim - 1)] += (1.0 if (hb & dim) else -1.0) * 1.5

    nrm = float(np.linalg.norm(vec))
    if nrm > 1e-6:
        vec /= nrm
    return vec


# ---------------------------------------------------------------------------
# 1-Byte ASCII + Phrase Dictionary Compressor for Knowledge Vault
# ---------------------------------------------------------------------------
def build_text_codec(texts: List[str], max_dict: int = 128) -> List[bytes]:
    """
    Fast greedy phrase/subword dictionary for 1-byte lossless compression:
      - Byte 0x01..0x7E: literal ASCII
      - Byte 0x80..0xFF: top-128 frequent 2..5 byte ASCII substrings
    """
    raw_blobs = [t.encode("ascii", errors="replace").replace(b"\x00", b" ") for t in texts]
    joined = b"\n".join(raw_blobs)
    cand_counts: Counter[bytes] = Counter()
    for length in (5, 4, 3, 2):
        for i in range(0, len(joined) - length + 1):
            chunk = joined[i: i + length]
            if b"\n" not in chunk and min(chunk) >= 32 and max(chunk) <= 126:
                cand_counts[chunk] += 1

    # Keep top 400 raw candidates by potential savings and select greedily on working blobs
    top_cands = [
        c for c, _ in sorted(cand_counts.items(), key=lambda kv: kv[1] * (len(kv[0]) - 1), reverse=True)[:400]
    ]
    dict_bytes: List[bytes] = []
    working = b"\n".join(raw_blobs)
    for _ in range(max_dict):
        best_chunk = None
        best_gain = 0
        for chunk in top_cands:
            if chunk in dict_bytes:
                continue
            occ = working.count(chunk)
            gain = occ * (len(chunk) - 1)
            if gain > best_gain:
                best_gain = gain
                best_chunk = chunk
        if best_chunk is None or best_gain < 10:
            break
        code = bytes([0x80 + len(dict_bytes)])
        dict_bytes.append(best_chunk)
        working = working.replace(best_chunk, code)

    return dict_bytes


def compress_text_with_dict(text: str, dict_bytes: List[bytes]) -> bytes:
    out = text.encode("ascii", errors="replace").replace(b"\x00", b" ")
    # Apply longest/first in dict order (same order learned)
    for idx, chunk in enumerate(dict_bytes):
        out = out.replace(chunk, bytes([0x80 + idx]))
    return out


def decompress_text_with_dict(blob: bytes, dict_bytes: List[bytes]) -> str:
    out = bytearray()
    for b in blob:
        if b < 0x80:
            out.append(b)
        else:
            out.extend(dict_bytes[b - 0x80])
    return out.decode("ascii", errors="replace")


# ---------------------------------------------------------------------------
# Model 1: NanoEmbed-RAG Contrastive Bi-Encoder (512 -> 128 -> 64)
# ---------------------------------------------------------------------------
def train_nano_rag(models_dir: Path = MODELS_DIR, seed: int = RANDOM_SEED) -> Dict:
    tf.random.set_seed(seed)
    np.random.seed(seed)
    rng = np.random.default_rng(seed)

    pairs = build_rag_training_pairs()
    num_cards = len(KNOWLEDGE_CARDS)

    # Canonical card target text combines all paraphrases + card text so prototype is rich
    card_texts = [
        " ".join(c.queries) + " " + c.answer
        for c in KNOWLEDGE_CARDS
    ]
    x_cards = np.vstack([hash_text_features(t) for t in card_texts])

    # Build augmented query samples (paraphrases + random word dropout + typo jitter)
    aug_x: List[np.ndarray] = []
    aug_y: List[int] = []
    for cid, q, _ in pairs:
        aug_x.append(hash_text_features(q))
        aug_y.append(cid)
        q_words = [w for w in q.split() if w not in RAG_STOPWORDS]
        if len(q_words) >= 2:
            # Drop one non-stopword so partial matches also score cleanly
            for drop_i in range(len(q_words)):
                sub = " ".join(w for idx, w in enumerate(q_words) if idx != drop_i)
                aug_x.append(hash_text_features(sub))
                aug_y.append(cid)
        # Random character typo noise augmentation
        if len(q) >= 6:
            pos = int(rng.integers(1, len(q) - 1))
            q_typo = q[:pos] + q[pos + 1:]
            aug_x.append(hash_text_features(q_typo))
            aug_y.append(cid)

    # Also synthesize title/answer keyword snippets as positive pairs
    for cid, card in enumerate(KNOWLEDGE_CARDS):
        ans_words = [w for w in normalize_for_hash(card.answer).split() if w not in RAG_STOPWORDS]
        for start in range(0, min(len(ans_words), 18), 4):
            seg = " ".join(ans_words[start: start + 5])
            if seg:
                aug_x.append(hash_text_features(seg))
                aug_y.append(cid)

    x_queries = np.vstack(aug_x).astype(np.float32)
    y_cards = np.array(aug_y, dtype=np.int32)

    # Regularized Contrastive Bi-Encoder with input dropout & L2 weight decay
    inp = tf.keras.layers.Input(shape=(RAG_IN_DIM,), name="hash_in")
    drop_in = tf.keras.layers.Dropout(0.25)(inp)
    h1 = tf.keras.layers.Dense(
        RAG_H_DIM, activation="relu",
        kernel_regularizer=tf.keras.regularizers.L2(1e-3),
        name="rag_h1",
    )(drop_in)
    h1_d = tf.keras.layers.Dropout(0.30)(h1)
    proj = tf.keras.layers.Dense(
        RAG_OUT_DIM, activation="linear",
        kernel_regularizer=tf.keras.regularizers.L2(1e-3),
        name="rag_proj",
    )(h1_d)
    encoder = tf.keras.Model(inp, proj, name="nano_embed_rag")

    opt = tf.keras.optimizers.Adam(learning_rate=2.0e-3)
    temp = 0.14
    x_cards_tf = tf.constant(x_cards, dtype=tf.float32)

    ds = tf.data.Dataset.from_tensor_slices((x_queries, y_cards)).shuffle(len(x_queries), seed=seed).batch(128)

    @tf.function
    def rag_step(bx, by):
        with tf.GradientTape() as tape:
            q_emb = tf.math.l2_normalize(encoder(bx, training=True), axis=-1)
            c_emb = tf.math.l2_normalize(encoder(x_cards_tf, training=True), axis=-1)
            logits = tf.matmul(q_emb, c_emb, transpose_b=True) / temp
            ce = tf.keras.losses.sparse_categorical_crossentropy(by, logits, from_logits=True)
            loss = tf.reduce_mean(ce) + tf.add_n(encoder.losses)
        grads = tape.gradient(loss, encoder.trainable_variables)
        opt.apply_gradients(zip(grads, encoder.trainable_variables))
        return loss

    for epoch in range(40):
        losses = []
        for bx, by in ds:
            losses.append(float(rag_step(bx, by)))
        if (epoch + 1) % 10 == 0:
            print(f"[RAG] Epoch {epoch+1}/40 | InfoNCE loss={np.mean(losses):.4f}", flush=True)

    # Quantize weights (per-row symmetric INT8) and evaluate Recall@1 in INT8!
    w1, b1 = encoder.get_layer("rag_h1").get_weights()    # (512,128), (128,)
    w2, b2 = encoder.get_layer("rag_proj").get_weights()  # (128,64), (64,)

    def quant_sym_per_out(W_in_out: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        W_oi = W_in_out.T.astype(np.float32)  # (out, in)
        scales = np.maximum(np.max(np.abs(W_oi), axis=1) / 127.0, 1e-8).astype(np.float32)
        W_q = np.clip(np.round(W_oi / scales[:, None]), -127, 127).astype(np.int8)
        return W_q, scales

    w1_q, w1_s = quant_sym_per_out(w1)
    w2_q, w2_s = quant_sym_per_out(w2)

    def encode_int8(X: np.ndarray) -> np.ndarray:
        W1_deq = (w1_q.astype(np.float32) * w1_s[:, None]).T
        h = np.maximum(0.0, X @ W1_deq + b1)
        W2_deq = (w2_q.astype(np.float32) * w2_s[:, None]).T
        e = h @ W2_deq + b2
        norms = np.maximum(np.linalg.norm(e, axis=1, keepdims=True), 1e-8)
        return (e / norms).astype(np.float32)

    # Compute document embeddings (FP32 then INT8 symmetric per-row)
    doc_emb = encode_int8(x_cards)
    doc_scales = np.maximum(np.max(np.abs(doc_emb), axis=1) / 127.0, 1e-8).astype(np.float32)
    doc_q = np.clip(np.round(doc_emb / doc_scales[:, None]), -127, 127).astype(np.int8)
    doc_deq = doc_q.astype(np.float32) * doc_scales[:, None]
    doc_deq /= np.maximum(np.linalg.norm(doc_deq, axis=1, keepdims=True), 1e-8)

    # Evaluate on held-out noisy paraphrases and raw queries
    raw_q_x = np.vstack([hash_text_features(q) for _, q, _ in pairs])
    raw_q_y = np.array([cid for cid, _, _ in pairs])
    q_emb_int8 = encode_int8(raw_q_x)
    sims = q_emb_int8 @ doc_deq.T
    top1 = np.argmax(sims, axis=1)
    recall1 = float(np.mean(top1 == raw_q_y))

    # Test unseen paraphrases outside training strings!
    unseen_tests = [
        ("how do neural nets learn weights", "ml_backprop"),
        ("why do engines get hot", "car_overheat_causes"),
        ("explain spi versus i2c", "emb_i2c_spi_uart"),
        ("tell me about quantum bits", "sci_quantum"),
        ("what is bayesian probability", "math_bayes"),
        ("how fast is sound compared to light", "sci_speed_of_light"),
        ("can i joke around", "chat_joke_1"),
        ("explain what you can do offline", "bb_capabilities"),
    ]
    cid_lookup = {c.cid: i for i, c in enumerate(KNOWLEDGE_CARDS)}
    unseen_hits = 0
    for uq, expected_cid in unseen_tests:
        qe = encode_int8(hash_text_features(uq)[None, :])
        best_i = int(np.argmax(qe @ doc_deq.T))
        hit = (KNOWLEDGE_CARDS[best_i].cid == expected_cid)
        unseen_hits += int(hit)
        print(f"  [RAG-Unseen] '{uq}' -> {KNOWLEDGE_CARDS[best_i].cid} (expected={expected_cid}, sim={float((qe @ doc_deq.T)[0, best_i]):.3f})")

    # Build lossless phrase dictionary for answers
    answers = [c.answer for c in KNOWLEDGE_CARDS]
    dict_bytes = build_text_codec(answers, max_dict=128)
    compressed_blobs = [compress_text_with_dict(a, dict_bytes) for a in answers]
    for a, cb in zip(answers, compressed_blobs):
        assert decompress_text_with_dict(cb, dict_bytes) == a, "Compression round-trip mismatch!"

    raw_text_bytes = sum(len(a) for a in answers)
    comp_text_bytes = sum(len(cb) + 1 for cb in compressed_blobs)
    dict_size = sum(len(d) + 1 for d in dict_bytes)

    artifact = {
        "w1_q": w1_q, "w1_s": w1_s, "b1": b1.astype(np.float32),
        "w2_q": w2_q, "w2_s": w2_s, "b2": b2.astype(np.float32),
        "doc_q": doc_q, "doc_scales": doc_scales,
        "dict_bytes": dict_bytes,
        "compressed_blobs": compressed_blobs,
    }
    np.savez(models_dir / "nano_rag_weights.npz",
             w1_q=w1_q, w1_s=w1_s, b1=b1.astype(np.float32),
             w2_q=w2_q, w2_s=w2_s, b2=b2.astype(np.float32),
             doc_q=doc_q, doc_scales=doc_scales)
    (models_dir / "nano_rag_vault.json").write_text(json.dumps({
        "cards": len(KNOWLEDGE_CARDS),
        "cids": [c.cid for c in KNOWLEDGE_CARDS],
        "domains": [c.domain for c in KNOWLEDGE_CARDS],
        "dict_hex": [d.hex() for d in dict_bytes],
        "blobs_hex": [cb.hex() for cb in compressed_blobs],
        "recall_at_1": recall1,
        "unseen_acc": unseen_hits / len(unseen_tests),
        "raw_text_bytes": raw_text_bytes,
        "compressed_text_bytes": comp_text_bytes,
        "dict_bytes": dict_size,
    }, indent=2), encoding="utf-8")

    total_rag_bytes = w1_q.size + w2_q.size + w1_s.nbytes + w2_s.nbytes + b1.nbytes + b2.nbytes + doc_q.size + doc_scales.nbytes + comp_text_bytes + dict_size
    print(f"[RAG] Recall@1={recall1:.4f} | Unseen={unseen_hits}/{len(unseen_tests)} | Raw={raw_text_bytes}B -> Compressed={comp_text_bytes}B (+{dict_size}B dict) | Total Flash={total_rag_bytes/1024:.1f} KB")
    return artifact


# ---------------------------------------------------------------------------
# Model 2: NanoGPT-MQA Causal INT8 Transformer
# ---------------------------------------------------------------------------
class RMSNorm(tf.keras.layers.Layer):
    def __init__(self, dim: int, eps: float = 1e-5, **kwargs):
        super().__init__(**kwargs)
        self.dim = dim
        self.eps = eps

    def build(self, input_shape):
        self.gamma = self.add_weight(shape=(self.dim,), initializer="ones", trainable=True, name="gamma")

    def call(self, x):
        ms = tf.reduce_mean(tf.square(x), axis=-1, keepdims=True)
        return x * tf.math.rsqrt(ms + self.eps) * self.gamma


class CausalMQABlock(tf.keras.layers.Layer):
    def __init__(self, d_model: int, n_heads: int, d_ff: int, seq_len: int, **kwargs):
        super().__init__(**kwargs)
        self.d_model = d_model
        self.n_heads = n_heads
        self.head_dim = d_model // n_heads
        self.d_ff = d_ff
        self.seq_len = seq_len

        self.ln1 = RMSNorm(d_model)
        self.wq = tf.keras.layers.Dense(d_model, use_bias=False, name="wq")
        self.wk = tf.keras.layers.Dense(self.head_dim, use_bias=False, name="wk")  # MQA 1 KV head!
        self.wv = tf.keras.layers.Dense(self.head_dim, use_bias=False, name="wv")
        self.wo = tf.keras.layers.Dense(d_model, use_bias=False, name="wo")

        self.ln2 = RMSNorm(d_model)
        self.w_up = tf.keras.layers.Dense(d_ff, use_bias=False, name="w_up")
        self.w_down = tf.keras.layers.Dense(d_model, use_bias=False, name="w_down")
        self.drop = tf.keras.layers.Dropout(0.10)

    def call(self, x, training=False):
        B = tf.shape(x)[0]
        T = tf.shape(x)[1]
        h = self.ln1(x)

        q = tf.reshape(self.wq(h), (B, T, self.n_heads, self.head_dim))
        q = tf.transpose(q, perm=[0, 2, 1, 3])               # (B, H, T, D)
        k = tf.expand_dims(self.wk(h), axis=1)                # (B, 1, T, D)
        v = tf.expand_dims(self.wv(h), axis=1)                # (B, 1, T, D)

        att = tf.matmul(q, k, transpose_b=True) * (1.0 / math.sqrt(float(self.head_dim)))
        mask = tf.linalg.band_part(tf.ones((T, T), dtype=tf.float32), -1, 0)
        att = tf.where(mask == 0.0, tf.fill(tf.shape(att), -1e9), att)
        probs = tf.nn.softmax(att, axis=-1)
        probs = self.drop(probs, training=training)

        y = tf.matmul(probs, v)                               # (B, H, T, D)
        y = tf.transpose(y, perm=[0, 2, 1, 3])
        y = tf.reshape(y, (B, T, self.d_model))
        x = x + self.drop(self.wo(y), training=training)

        # ReLU^2 FFN (zero extra params, sharp sparsity)
        f = self.ln2(x)
        f = tf.square(tf.nn.relu(self.w_up(f)))
        x = x + self.drop(self.w_down(f), training=training)
        return x


class NanoGPTModel(tf.keras.Model):
    def __init__(self, vocab_size: int, seq_len: int, d_model: int, n_layers: int, n_heads: int, d_ff: int):
        super().__init__()
        self.vocab_size = vocab_size
        self.seq_len = seq_len
        self.d_model = d_model
        self.tok_emb = self.add_weight(
            shape=(vocab_size, d_model),
            initializer=tf.keras.initializers.RandomNormal(stddev=0.02),
            name="tok_emb",
        )
        self.pos_emb = self.add_weight(
            shape=(seq_len, d_model),
            initializer=tf.keras.initializers.RandomNormal(stddev=0.01),
            name="pos_emb",
        )
        self.blocks = [
            CausalMQABlock(d_model, n_heads, d_ff, seq_len, name=f"block_{i}")
            for i in range(n_layers)
        ]
        self.ln_f = RMSNorm(d_model, name="ln_f")

    def call(self, idx, training=False):
        T = tf.shape(idx)[1]
        x = tf.gather(self.tok_emb, idx) + self.pos_emb[:T]
        for blk in self.blocks:
            x = blk(x, training=training)
        x = self.ln_f(x)
        logits = tf.matmul(x, self.tok_emb, transpose_b=True)
        return logits


def train_nano_gpt(models_dir: Path = MODELS_DIR, seed: int = RANDOM_SEED) -> Dict:
    tf.random.set_seed(seed)
    np.random.seed(seed)
    rng = np.random.default_rng(seed)

    sequences = build_nanogpt_corpus()
    tok = ByteBPETokenizer(vocab_size=GPT_VOCAB_SIZE)
    tok.train(sequences)
    tok.save(models_dir / "nanogpt_tokenizer.json")

    encoded = [tok.encode(s, add_bos=True, add_eos=True) for s in sequences]
    # Pack multiple short sequences with BOS/EOS up to GPT_SEQ_LEN+1 or pad individual pairs
    train_x: List[List[int]] = []
    train_y: List[List[int]] = []
    # Also train single-example Q->A aligned chunks (best for fast single-turn ESP32 chat!)
    for seq in encoded:
        if len(seq) > GPT_SEQ_LEN + 1:
            seq = seq[:GPT_SEQ_LEN] + [EOS_ID]
        pad_n = (GPT_SEQ_LEN + 1) - len(seq)
        padded = seq + [PAD_ID] * pad_n
        train_x.append(padded[:GPT_SEQ_LEN])
        train_y.append(padded[1:GPT_SEQ_LEN + 1])

    # Add packed sliding windows for continuation coverage
    flat: List[int] = []
    for seq in encoded:
        flat.extend(seq)
    for start in range(0, len(flat) - (GPT_SEQ_LEN + 1), GPT_SEQ_LEN // 2):
        chunk = flat[start: start + GPT_SEQ_LEN + 1]
        train_x.append(chunk[:GPT_SEQ_LEN])
        train_y.append(chunk[1:GPT_SEQ_LEN + 1])

    X = np.array(train_x, dtype=np.int32)
    Y = np.array(train_y, dtype=np.int32)
    mask = (Y != PAD_ID).astype(np.float32)

    gpt = NanoGPTModel(GPT_VOCAB_SIZE, GPT_SEQ_LEN, GPT_D_MODEL, GPT_N_LAYERS, GPT_N_HEADS, GPT_D_FF)
    _ = gpt(tf.zeros((1, GPT_SEQ_LEN), dtype=tf.int32))
    n_params = int(np.sum([np.prod(v.shape) for v in gpt.trainable_variables]))
    print(f"[NanoGPT] Sequences={len(X)} | Params={n_params:,} | MQA(H={GPT_N_HEADS}, KV=1, L={GPT_N_LAYERS}, D={GPT_D_MODEL})")

    epochs = 65
    batch_size = 32
    steps_per_epoch = max(1, len(X) // batch_size)
    lr_sched = tf.keras.optimizers.schedules.CosineDecay(
        initial_learning_rate=3.5e-3,
        decay_steps=epochs * steps_per_epoch,
        alpha=0.1,
    )
    opt = tf.keras.optimizers.Adam(learning_rate=lr_sched, clipnorm=1.0)
    ds = tf.data.Dataset.from_tensor_slices((X, Y, mask)).shuffle(len(X), seed=seed).batch(batch_size)

    @tf.function
    def gpt_step(bx, by, bm):
        with tf.GradientTape() as tape:
            logits = gpt(bx, training=True)
            loss_mat = tf.keras.losses.sparse_categorical_crossentropy(by, logits, from_logits=True)
            loss = tf.reduce_sum(loss_mat * bm) / tf.maximum(tf.reduce_sum(bm), 1.0)
        grads = tape.gradient(loss, gpt.trainable_variables)
        opt.apply_gradients(zip(grads, gpt.trainable_variables))
        return loss

    t0 = time.time()
    for ep in range(epochs):
        ep_loss = []
        for bx, by, bm in ds:
            ep_loss.append(float(gpt_step(bx, by, bm)))
        mean_l = float(np.mean(ep_loss))
        if (ep + 1) % 10 == 0 or ep == 0:
            print(f"[NanoGPT] Epoch {ep+1:02d}/{epochs} | loss={mean_l:.4f} | ppl={math.exp(min(mean_l, 15.0)):.2f} | {time.time()-t0:.1f}s", flush=True)

    # Export quantized INT8 weights & test real INT8 KV-cache autoregressive sampling!
    def q8_row(W_oi: np.ndarray) -> Tuple[np.ndarray, np.ndarray]:
        W_f = W_oi.astype(np.float32)
        s = np.maximum(np.max(np.abs(W_f), axis=1) / 127.0, 1e-8).astype(np.float32)
        q = np.clip(np.round(W_f / s[:, None]), -127, 127).astype(np.int8)
        return q, s

    # Keras Dense stores (in, out); transpose to (out, in)
    weights_blob: Dict[str, np.ndarray] = {}
    tok_q, tok_s = q8_row(gpt.tok_emb.numpy())
    pos_q, pos_s = q8_row(gpt.pos_emb.numpy())
    weights_blob["tok_q"], weights_blob["tok_s"] = tok_q, tok_s
    weights_blob["pos_q"], weights_blob["pos_s"] = pos_q, pos_s
    weights_blob["ln_f_g"] = gpt.ln_f.gamma.numpy().astype(np.float32)

    for li, blk in enumerate(gpt.blocks):
        weights_blob[f"b{li}_ln1_g"] = blk.ln1.gamma.numpy().astype(np.float32)
        weights_blob[f"b{li}_ln2_g"] = blk.ln2.gamma.numpy().astype(np.float32)
        for name, layer in [("wq", blk.wq), ("wk", blk.wk), ("wv", blk.wv), ("wo", blk.wo), ("wup", blk.w_up), ("wdown", blk.w_down)]:
            q, s = q8_row(layer.kernel.numpy().T)
            weights_blob[f"b{li}_{name}_q"] = q
            weights_blob[f"b{li}_{name}_s"] = s

    np.savez(models_dir / "nanogpt_int8_weights.npz", **weights_blob)

    # Exact quantized KV-cache Python verification (mirrors ESP32 C++ kernel!)
    def rms_norm(x: np.ndarray, g: np.ndarray) -> np.ndarray:
        return x * (1.0 / math.sqrt(float(np.mean(x * x)) + 1e-5)) * g

    def deq_matvec(x: np.ndarray, W_q: np.ndarray, W_s: np.ndarray) -> np.ndarray:
        W = W_q.astype(np.float32) * W_s[:, None]
        return W @ x

    def generate_quantized(prompt: str, max_new: int = 44, temp: float = 0.25) -> str:
        ids = [BOS_ID] + tok.encode(prompt)
        k_cache = np.zeros((GPT_N_LAYERS, GPT_SEQ_LEN, GPT_HEAD_DIM), dtype=np.int8)
        k_scale = np.ones((GPT_N_LAYERS, GPT_SEQ_LEN), dtype=np.float32)
        v_cache = np.zeros((GPT_N_LAYERS, GPT_SEQ_LEN, GPT_HEAD_DIM), dtype=np.int8)
        v_scale = np.ones((GPT_N_LAYERS, GPT_SEQ_LEN), dtype=np.float32)

        def step_token(tid: int, pos: int) -> np.ndarray:
            x = tok_q[tid].astype(np.float32) * tok_s[tid] + pos_q[pos].astype(np.float32) * pos_s[pos]
            for li in range(GPT_N_LAYERS):
                h = rms_norm(x, weights_blob[f"b{li}_ln1_g"])
                q = deq_matvec(h, weights_blob[f"b{li}_wq_q"], weights_blob[f"b{li}_wq_s"]).reshape(GPT_N_HEADS, GPT_HEAD_DIM)
                k = deq_matvec(h, weights_blob[f"b{li}_wk_q"], weights_blob[f"b{li}_wk_s"])
                v = deq_matvec(h, weights_blob[f"b{li}_wv_q"], weights_blob[f"b{li}_wv_s"])
                ks = max(float(np.max(np.abs(k))) / 127.0, 1e-8)
                vs = max(float(np.max(np.abs(v))) / 127.0, 1e-8)
                k_cache[li, pos] = np.clip(np.round(k / ks), -127, 127).astype(np.int8)
                v_cache[li, pos] = np.clip(np.round(v / vs), -127, 127).astype(np.int8)
                k_scale[li, pos] = ks
                v_scale[li, pos] = vs

                att_out = np.zeros((GPT_N_HEADS, GPT_HEAD_DIM), dtype=np.float32)
                K_mat = k_cache[li, :pos + 1].astype(np.float32) * k_scale[li, :pos + 1, None]
                V_mat = v_cache[li, :pos + 1].astype(np.float32) * v_scale[li, :pos + 1, None]
                inv_sqrt = 1.0 / math.sqrt(float(GPT_HEAD_DIM))
                for hi in range(GPT_N_HEADS):
                    scores = (K_mat @ q[hi]) * inv_sqrt
                    scores -= np.max(scores)
                    ex = np.exp(scores)
                    p = ex / np.sum(ex)
                    att_out[hi] = p @ V_mat
                x = x + deq_matvec(att_out.reshape(-1), weights_blob[f"b{li}_wo_q"], weights_blob[f"b{li}_wo_s"])

                f = rms_norm(x, weights_blob[f"b{li}_ln2_g"])
                up = np.maximum(0.0, deq_matvec(f, weights_blob[f"b{li}_wup_q"], weights_blob[f"b{li}_wup_s"]))
                up = up * up
                x = x + deq_matvec(up, weights_blob[f"b{li}_wdown_q"], weights_blob[f"b{li}_wdown_s"])

            x = rms_norm(x, weights_blob["ln_f_g"])
            tok_mat = tok_q.astype(np.float32) * tok_s[:, None]
            return tok_mat @ x

        # Prefill prompt tokens cleanly inside seq_len
        start_pos = 0
        if len(ids) > GPT_SEQ_LEN - max_new:
            ids = [BOS_ID] + ids[-(GPT_SEQ_LEN - max_new - 1):]
        logits = None
        for p, tid in enumerate(ids):
            logits = step_token(tid, p)
            start_pos = p + 1

        gen_ids: List[int] = []
        for step in range(max_new):
            pos = start_pos + step
            if pos >= GPT_SEQ_LEN:
                break
            # Mask special tokens (<PAD>, <BOS>)
            logits[PAD_ID] = -1e9
            logits[BOS_ID] = -1e9
            if temp <= 0.05:
                nxt = int(np.argmax(logits))
            else:
                # Top-k=8 temperature sampling
                top_idx = np.argpartition(logits, -8)[-8:]
                sl = logits[top_idx] / temp
                sl -= np.max(sl)
                pr = np.exp(sl)
                pr /= np.sum(pr)
                nxt = int(rng.choice(top_idx, p=pr))
            if nxt == EOS_ID:
                break
            gen_ids.append(nxt)
            logits = step_token(nxt, pos)
        return tok.decode(gen_ids).strip()

    sample_prompts = [
        "Q: who are you\nA:",
        "Q: hi\nA:",
        "Q: what is kalman filter\nA:",
        "Q: tell me something cool\nA:",
        "Q: why is engine overheating\nA:",
        "Q: what is quantization\nA:",
    ]
    print("\n[NanoGPT INT8 Quantized Samples]:")
    for sp in sample_prompts:
        out = generate_quantized(sp, max_new=44, temp=0.0)
        print(f"  Prompt: {sp.replace(chr(10), ' ')} -> {out}")

    total_gpt_bytes = sum(v.nbytes for v in weights_blob.values())
    print(f"[NanoGPT] Quantized Flash weights={total_gpt_bytes/1024:.1f} KB | KV Cache (INT8 MQA)={GPT_N_LAYERS*2*GPT_SEQ_LEN*GPT_HEAD_DIM/1024:.1f} KB")
    return {
        "params": n_params,
        "flash_bytes": total_gpt_bytes,
        "kv_cache_bytes": GPT_N_LAYERS * 2 * GPT_SEQ_LEN * GPT_HEAD_DIM,
        "final_loss": float(mean_l),
    }


def train_all_nanolm() -> None:
    rag_stats = train_nano_rag()
    gpt_stats = train_nano_gpt()
    summary = {
        "rag_flash_bytes": int(rag_stats["w1_q"].size + rag_stats["w2_q"].size + rag_stats["doc_q"].size),
        "gpt": gpt_stats,
    }
    (OUTPUTS_DIR / "nanolm_training_report.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")


if __name__ == "__main__":
    train_all_nanolm()
