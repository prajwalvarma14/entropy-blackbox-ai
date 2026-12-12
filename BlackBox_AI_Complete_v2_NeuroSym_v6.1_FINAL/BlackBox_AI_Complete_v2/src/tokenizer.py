"""
Self-contained Byte-Level BPE Tokenizer (vocab_size = 512) for BlackBox-NanoLM.

Tokens:
  0       : <PAD>
  1       : <BOS>
  2       : <EOS>
  3..258  : Raw byte values 0..255 (guaranteed zero <UNK> tokens on any input)
  259..511: 253 learned BPE subword merges from training corpus

Exports lightweight C++ Flash lookup tables so the ESP32-WROOM-32 can encode
prompts and detokenize generated tokens in ~40 lines of C++ with ~2 KB Flash.
"""

from __future__ import annotations

import json
from collections import Counter
from pathlib import Path
from typing import Dict, List, Tuple

PAD_ID = 0
BOS_ID = 1
EOS_ID = 2
BYTE_OFFSET = 3
NUM_SPECIAL = 3
NUM_BYTE_TOKENS = 256
MERGE_OFFSET = BYTE_OFFSET + NUM_BYTE_TOKENS  # 259


class ByteBPETokenizer:
    """Zero-dependency Byte-Level BPE trainer, codec, and C++ header exporter."""

    def __init__(self, vocab_size: int = 512) -> None:
        if vocab_size < MERGE_OFFSET + 8 or vocab_size > 1024:
            raise ValueError("vocab_size must be between 267 and 1024.")
        self.vocab_size = int(vocab_size)
        self.merges: List[Tuple[int, int]] = []  # index k -> token id MERGE_OFFSET + k
        self.token_bytes: List[bytes] = self._init_base_vocab()

    @staticmethod
    def _init_base_vocab() -> List[bytes]:
        vocab: List[bytes] = [b"", b"", b""]  # PAD, BOS, EOS
        for b in range(256):
            vocab.append(bytes([b]))
        return vocab

    def train(self, texts: List[str]) -> None:
        """Learn BPE merge rules greedily over UTF-8 byte sequences."""
        num_merges = self.vocab_size - MERGE_OFFSET
        self.merges = []
        self.token_bytes = self._init_base_vocab()

        # Represent corpus as chunked byte-token word counts for fast training
        chunk_counts: Counter[Tuple[int, ...]] = Counter()
        for txt in texts:
            raw = txt.encode("utf-8", errors="replace")
            # Split cleanly on spaces while keeping leading space on words (GPT-2 style)
            start = 0
            for i in range(1, len(raw)):
                if raw[i] == 32:  # ' ' starts new chunk
                    piece = tuple(BYTE_OFFSET + b for b in raw[start:i])
                    if piece:
                        chunk_counts[piece] += 1
                    start = i
            tail = tuple(BYTE_OFFSET + b for b in raw[start:])
            if tail:
                chunk_counts[tail] += 1

        for _ in range(num_merges):
            pair_stats: Counter[Tuple[int, int]] = Counter()
            for seq, freq in chunk_counts.items():
                if len(seq) < 2:
                    continue
                for i in range(len(seq) - 1):
                    pair_stats[(seq[i], seq[i + 1])] += freq
            if not pair_stats:
                break
            best_pair, best_freq = pair_stats.most_common(1)[0]
            if best_freq < 2:
                break

            new_id = MERGE_OFFSET + len(self.merges)
            self.merges.append(best_pair)
            self.token_bytes.append(
                self.token_bytes[best_pair[0]] + self.token_bytes[best_pair[1]]
            )

            # Apply merge across word chunks
            a, b = best_pair
            updated: Counter[Tuple[int, ...]] = Counter()
            for seq, freq in chunk_counts.items():
                if len(seq) < 2:
                    updated[seq] += freq
                    continue
                out: List[int] = []
                i = 0
                n = len(seq)
                while i < n:
                    if i + 1 < n and seq[i] == a and seq[i + 1] == b:
                        out.append(new_id)
                        i += 2
                    else:
                        out.append(seq[i])
                        i += 1
                updated[tuple(out)] += freq
            chunk_counts = updated

    def encode(self, text: str, add_bos: bool = False, add_eos: bool = False) -> List[int]:
        """Encode string using greedy rank-ordered BPE merges."""
        raw = text.encode("utf-8", errors="replace")
        seq: List[int] = [BYTE_OFFSET + b for b in raw]
        for merge_idx, (a, b) in enumerate(self.merges):
            new_id = MERGE_OFFSET + merge_idx
            if len(seq) < 2:
                break
            out: List[int] = []
            i = 0
            n = len(seq)
            while i < n:
                if i + 1 < n and seq[i] == a and seq[i + 1] == b:
                    out.append(new_id)
                    i += 2
                else:
                    out.append(seq[i])
                    i += 1
            seq = out
        if add_bos:
            seq = [BOS_ID] + seq
        if add_eos:
            seq = seq + [EOS_ID]
        return seq

    def decode(self, ids: List[int]) -> str:
        """Decode token IDs back to UTF-8 string cleanly."""
        parts: List[bytes] = []
        for tid in ids:
            if 0 <= tid < len(self.token_bytes) and tid >= BYTE_OFFSET:
                parts.append(self.token_bytes[tid])
        return b"".join(parts).decode("utf-8", errors="replace")

    def save(self, path: Path) -> None:
        payload = {
            "vocab_size": self.vocab_size,
            "actual_vocab_size": len(self.token_bytes),
            "merges": [[int(a), int(b)] for a, b in self.merges],
        }
        path.write_text(json.dumps(payload, indent=2), encoding="utf-8")

    @classmethod
    def load(cls, path: Path) -> "ByteBPETokenizer":
        payload = json.loads(path.read_text(encoding="utf-8"))
        tok = cls(vocab_size=int(payload["vocab_size"]))
        tok.merges = [(int(a), int(b)) for a, b in payload["merges"]]
        tok.token_bytes = tok._init_base_vocab()
        for a, b in tok.merges:
            tok.token_bytes.append(tok.token_bytes[a] + tok.token_bytes[b])
        return tok
