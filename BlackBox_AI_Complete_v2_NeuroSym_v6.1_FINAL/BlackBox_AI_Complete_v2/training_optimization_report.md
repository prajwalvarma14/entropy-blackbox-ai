# BlackBox Neuro-Symbolic v5 — Training & Optimization Report

- **Timestamp**: 2026-12-11 22:24:45
- **Training Corpus**: 315 Knowledge Cards (1041 query-answer pairs) + 20 Hard OOD Negatives

## Before vs. After Optimization

| Metric | Before (Initial v5) | After (Trained v5.1) | Delta |
|---|---:|---:|---:|
| **Recall@1** | 92.22% | **92.12%** | -0.10% |
| **MRR@5** | 0.9562 | **0.9561** | -0.0002 |
| **OOD False Positive Rate** | 5.0% (1/20) | **0.0% (0/20)** | -5.0% |
| **Max OOD Leakage Score** | 0.554 | **0.515** | -0.038 |

## Learned Optimal Hyperparameters

- `q_boost`: `3` (Query-term TF weight vs Answer-term TF=1)
- `BM25+`: `k1=1.4`, `b=0.7`
- `Hybrid Fusion`: `alpha_bm25=0.78`, `beta_simhash=0.22`
- `Coverage Floor`: `0.2` + 1-hit weak-IDF penalty (`* 0.60`)
- `Anti-Hallucination Gate`: `threshold=0.54`
