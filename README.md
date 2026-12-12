# Entropy / BlackBox AI — Offline Neuro-Symbolic Edge Diagnostics for Automotive ECUs

> **100% Offline Edge TinyML + Neuro-Symbolic Diagnostic Engine on ESP32-D0WD-V3, paired with a Kotlin/Jetpack Compose BLE Companion App and a Real-Time React/Supabase Engineer Console.**

[![Platform](https://img.shields.io/badge/Edge-ESP32--D0WD--V3%20%2F%20ESP32--WROOM--32-0f766e.svg)](#hardware--firmware-specifications)
[![TinyML](https://img.shields.io/badge/TinyML-Bare--Metal%20INT8%20(2%2C712%20B)-1d4ed8.svg)](#verified-benchmarks)
[![Hardware Proof](https://img.shields.io/badge/HIL%20Suite-10%2C152%2F10%2C339%20(98.19%25)-15803d.svg)](./Training/hackathon_hardware_proof_report.md)
[![Android](https://img.shields.io/badge/Android-Kotlin%20%2B%20Jetpack%20Compose-7c3aed.svg)](./Entropy/README.md)
[![Web](https://img.shields.io/badge/Web-React%2019%20%2B%20TypeScript%20%2B%20Vite-0284c7.svg)](./Entropy/web/package.json)
[![IBM Bob](https://img.shields.io/badge/Scaffolded%20with-IBM%20Bob-054ada.svg)](./BlackBox_AI/.bob/artifacts)

---

## Executive Overview

**Entropy / BlackBox AI** is a full-stack automotive black-box and predictive-maintenance platform designed to operate **with zero internet dependency** on an **ESP32-D0WD-V3** microcontroller while streaming diagnostics over Bluetooth Low Energy (BLE) to mobile and cloud engineering dashboards:

1. **Dual-Model Bare-Metal INT8 Anomaly Engine (2,712 bytes total weights)**:
   - **Masked Denoising Autoencoder (`5 -> 24 -> 8 -> 24 -> 5`)**: Unsupervised reconstruction MSE anomaly detector (1,112 weight bytes).
   - **Supervised Temporal Fault Classifier (`10 -> 32 -> 20 -> 8`)**: Multi-class fault identifier across 8 automotive states (1,600 weight bytes).
   - **8D Latent Mahalanobis Distance** + **5-Rule Sensor Fusion (`ai_fusion.h`)** + **Rolling Trend & Watchdog (`ai_trend.cpp`, `ai_watchdog.cpp`)**, running with **64 bytes** of stack scratch (`AI_TENSOR_ARENA_BYTES`) and zero TFLM runtime overhead.
2. **Offline Neuro-Symbolic Diagnostic & Q&A Engine (`v6.1`)**:
   - Hybrid retrieval combining **BM25+** (`k1=1.4`, `b=0.7`, `alpha=0.78`) and **SimHash-128** (`beta=0.22`), protected by an **Anti-Hallucination Gate** (`threshold=0.54`) and deterministic causal/math/OBD-II engines.
   - Verified **live on ESP32-D0WD-V3 hardware** (`COM12`, 240 MHz, 100% offline) across **10,339 test cases**, achieving a **98.19% pass rate (10,152/10,339)** with **p50 27.23 ms** round-trip latency and **450 µs** median on-chip parse time.
3. **Companion Ecosystem (`Entropy/`)**:
   - **Android App (`Entropy/app/`)**: Kotlin + Jetpack Compose BLE GATT client with live MSE oscilloscope, fault history, AI console, calibration controls, and Supabase cloud batch sync.
   - **Web Engineer Console (`Entropy/web/`)**: React 19 + TypeScript + Vite dashboard subscribing to Supabase REST + Realtime channels for multi-channel telemetry inspection.

---

## Repository Map

| Directory / File | Role | Status | Key Entry Points |
| :--- | :--- | :--- | :--- |
| **`BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/BlackBox_AI_Complete_v2/`** | **Canonical Production Edge AI & Firmware (v6.1)** — 5-feature Dual-Model INT8 training, NeuroSym vault optimizer, ESP32 C++ firmware | Production / Latest | [`train_and_optimize_neurosym.py`](./BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/BlackBox_AI_Complete_v2/train_and_optimize_neurosym.py), [`BlackBox_Firmware.ino`](./BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/BlackBox_AI_Complete_v2/firmware/BlackBox_Firmware/BlackBox_Firmware.ino) |
| **`Entropy/`** | **Mobile & Web Companion Apps** — Android Jetpack Compose BLE client + React/Vite Engineer Dashboard | Production | [`Entropy/README.md`](./Entropy/README.md), [`EntropyApp.kt`](./Entropy/app/src/main/java/com/example/entropy/ui/EntropyApp.kt), [`App.tsx`](./Entropy/web/src/App.tsx) |
| **`Training/`** | **All-in-One Studio & 10,339-Case Live HIL Hardware Proof** — Serial hardware test runner, full benchmark report & CSV logs | Verified Proof | [`Training/README.md`](./Training/README.md), [`blackbox_ai_studio.py`](./Training/blackbox_ai_studio.py), [`hackathon_hardware_proof_report.md`](./Training/hackathon_hardware_proof_report.md) |
| **`BlackBox_AI/`** | **Initial IBM Bob Prototype & Hardware Experiments** — Original 3-feature TinyML pipeline, IBM Bob design specs, temperature collection & ESP32 validation scripts | Foundation / R&D | [`main.py`](./BlackBox_AI/main.py), [`README.md`](./BlackBox_AI/README.md), [`.bob/artifacts/`](./BlackBox_AI/.bob/artifacts) |
| **`ARCHITECTURE.md`** | Deep-dive technical specification (models, NeuroSym math, GPIO/BLE/Supabase schemas) | Documentation | [`ARCHITECTURE.md`](./ARCHITECTURE.md) |
| **`BlackBox_Edge_Executive_Deck_Short.pptx`** | Executive summary presentation deck | Presentation | [`BlackBox_Edge_Executive_Deck_Short.pptx`](./BlackBox_Edge_Executive_Deck_Short.pptx) |

---

## End-to-End System Architecture

```mermaid
flowchart LR
    subgraph Hardware["Automotive Sensors (ESP32-WROOM-32 / D0WD-V3)"]
        S1["MAX6675\nEngine Temp (4 Hz)"]
        S2["MPU6050\nVibration & Shock (50 Hz)"]
        S3["INA219\n12V Voltage & Current (10 Hz)"]
    end

    subgraph Edge["On-Chip Edge AI (100% Offline)"]
        SC["Real 12V Car Scaler\n(scaler_v2.h)"]
        AE["Bare-Metal INT8 Autoencoder\n5 -> 24 -> 8 -> 24 -> 5\n(1,112 B weights)"]
        CLF["Bare-Metal INT8 Classifier\n10 -> 32 -> 20 -> 8\n(1,600 B weights)"]
        FUS["Sensor Fusion & Trend\n(ai_fusion.h, ai_trend.cpp)"]
        NS["Neuro-Symbolic Engine v6.1\nBM25+ + SimHash-128\nAnti-Hallucination Gate"]
    end

    subgraph Companion["Entropy Companion & Cloud"]
        BLE["BLE GATT NUS\n(1 Hz Telemetry + Alerts)"]
        AND["Android App\nKotlin + Jetpack Compose"]
        SUP["Supabase\nPostgres + Realtime"]
        WEB["Engineer Web Console\nReact 19 + TypeScript + Vite"]
    end

    S1 & S2 & S3 --> SC --> AE & CLF
    AE & CLF --> FUS --> BLE
    NS --> BLE
    BLE --> AND --> SUP --> WEB
```

---

## Verified Benchmarks

### 1. Edge TinyML Models (5-Feature Car ECU Synthetic Dataset)
Metrics sourced directly from [`evaluation_report.json`](./BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/BlackBox_AI_Complete_v2/outputs/evaluation_report.json) and [`esp32_readiness_report.json`](./BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/BlackBox_AI_Complete_v2/outputs/esp32_readiness_report.json):

| Model / Variant | Accuracy | Precision | Recall | F1-Score | False Positive Rate | Bare-Metal Weight Size |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: |
| **Autoencoder (Float32 Eval)** | 99.19% | 99.95% | 98.86% | 99.40% | 0.10% | — (AUC-ROC `0.9988`) |
| **Autoencoder (INT8 Quantized)** | 99.19% | 99.90% | 98.90% | 99.40% | 0.20% | **1,112 bytes** |
| **8-Class Fault Classifier (INT8)** | **99.16%** | — | — | — | — | **1,600 bytes** |
| **Classifier Binary Anomaly Gate** | **99.77%** | **100.00%** | **99.67%** | **99.83%** | **0.00%** | *(shared 2,712 B total)* |

- **Bit-exact bare-metal quantization**: `bare_metal_max_int8_diff = 0` for both Autoencoder and Classifier.
- **TFLite Micro compatibility**: Only `FULLY_CONNECTED` ops; INT8 model footprint `5.242 KB` Flash / `30.0 KB` estimated TFLM SRAM; bare-metal C++ deployment uses `AI_TENSOR_ARENA_BYTES = 64` bytes stack scratch.

### 2. Neuro-Symbolic Offline Engine & Live ESP32-D0WD-V3 Hardware Proof
Metrics sourced from [`training_optimization_report.md`](./BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/BlackBox_AI_Complete_v2/training_optimization_report.md) and [`hackathon_hardware_proof_report.md`](./Training/hackathon_hardware_proof_report.md):

| Benchmark | Result | Notes |
| :--- | :--- | :--- |
| **Live ESP32 Hardware HIL Suite** | **10,152 / 10,339 (98.19%)** | Executed over `COM12` on ESP32-D0WD-V3 (240 MHz Dual-Core, 0 internet) |
| **Round-Trip Query Latency** | **p50 27.23 ms** \| p95 37.12 ms \| p99 40.91 ms | `450 µs` median on-chip parse latency (`22.9 queries/sec`, `452.4 s` total) |
| **Vault Optimization (v5 -> v5.1)** | **92.12% Recall@1**, **0.9561 MRR@5** | 315 Knowledge Cards (1,041 Q&A pairs) |
| **Hard OOD False-Positive Rate** | **0.0% (0 / 20)** | Reduced from 5.0% via Anti-Hallucination Gate (`threshold=0.54`) |

---

## IBM Bob Development Provenance

The initial architecture, TinyML pipeline structure, and mobile application design specifications were scaffolded using **IBM Bob**. The original generated specification artifacts are preserved in [`BlackBox_AI/.bob/artifacts/`](./BlackBox_AI/.bob/artifacts/):
- [`blackbox-ai-app-design-specification.html`](./BlackBox_AI/.bob/artifacts/blackbox-ai-app-design-specification.html) — System & BLE UI specification
- [`blackbox-ai-flutter-app-full-function-prompt.html`](./BlackBox_AI/.bob/artifacts/blackbox-ai-flutter-app-full-function-prompt.html) — Full functional specification that evolved into the production Kotlin/Jetpack Compose Android client (`Entropy/app/`) and React/Vite Web Console (`Entropy/web/`).

---

## Quick Start

### 1. Train & Export Edge AI Models (Python)
```bash
cd BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/BlackBox_AI_Complete_v2
pip install -r ../../BlackBox_AI/requirements.txt
python src/train.py
python src/esp32_prep.py
python train_and_optimize_neurosym.py
```

### 2. Flash ESP32 Firmware (Arduino IDE / ESP32 Board Support)
1. Open [`BlackBox_Firmware.ino`](./BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/BlackBox_AI_Complete_v2/firmware/BlackBox_Firmware/BlackBox_Firmware.ino).
2. Configure `BLACKBOX_SIMULATED_SENSORS` (`0` for wired `MAX6675`/`MPU6050`/`INA219`, `1` for simulation profiles) in [`blackbox_config.h`](./BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/BlackBox_AI_Complete_v2/firmware/BlackBox_Firmware/blackbox_config.h).
3. Flash to ESP32-WROOM-32 / ESP32-D0WD-V3 (`115200` baud) and verify via serial `ai selftest` or `fusion`.

### 3. Run the Live Hardware-in-the-Loop Benchmark
```bash
cd Training
python blackbox_ai_studio.py --port COM12
# Or dry-run offline verification:
python blackbox_ai_studio.py test --dry-run
```

### 4. Launch the Web Engineer Console (`Entropy/web`)
```bash
cd Entropy/web
npm install
npm run dev
```

### 5. Build the Android Companion App (`Entropy/`)
```bash
cd Entropy
./gradlew assembleDebug
```
*(Requires Android SDK configured in `local.properties`, e.g., `sdk.dir=D:\\AndroidSDK`.)*
