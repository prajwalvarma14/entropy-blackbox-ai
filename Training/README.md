# Training Studio & Live Hardware Proof Suite

This directory contains the unified training/testing CLI and full hardware-in-the-loop (HIL) validation artifacts for **BlackBox Neuro-Symbolic v5.2+**.

## Contents
- [`blackbox_ai_studio.py`](./blackbox_ai_studio.py) — Single-file CLI studio supporting:
  - Live serial hardware test suite (`python blackbox_ai_studio.py --port COM12`)
  - Offline training & hyperparameter optimization (`python blackbox_ai_studio.py train`)
  - C++ Huffman vault export (`python blackbox_ai_studio.py export`)
- [`hackathon_hardware_proof_report.md`](./hackathon_hardware_proof_report.md) — Full 32-category live benchmark run on an **ESP32-D0WD-V3** (`COM12`, 240 MHz Dual-Core, 100% offline):
  - **10,152 / 10,339 passed (98.19%)** in `452.4 s` (`22.9 queries/sec`)
  - **p50 latency**: `27.23 ms` | **p95**: `37.12 ms` | **p99**: `40.91 ms` | **median on-chip parse**: `450 µs`
- [`hackathon_test_results.csv`](./hackathon_test_results.csv) — Per-case query/response/latency log across all 10,339 evaluations.
