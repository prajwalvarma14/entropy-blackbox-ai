# Autonomous Black-Box – TinyML Anomaly Detection

A lightweight, reproducible TinyML anomaly-detection prototype for a drone/EV crash-investigator black-box. The model is trained and profiled on a laptop using TensorFlow/Keras and TensorFlow Lite, and prepared for future deployment on an **ESP32-WROOM-32** using **TensorFlow Lite Micro (TFLM)**.

> **IMPORTANT NOTICE:** All sensor data generated and evaluated in this repository is **synthetic / simulated** (`SIMULATED_SYNTHETIC_NOT_REAL_MEASUREMENTS`), not real physical measurements. Furthermore, anomaly detection flags unusual sensor patterns and **does not** diagnose or claim specific mechanical failures.

## Project Structure

```text
BlackBox_AI/
├── main.py                  # End-to-end pipeline orchestrator
├── requirements.txt         # Python dependencies
├── README.md                # Setup, architecture, and usage guide
├── src/
│   ├── __init__.py
│   ├── config.py            # Fixed seeds, sensor/model hyperparameters, ESP32 limits
│   ├── data_generator.py    # Simulated drone/EV sensor data (normal & 4 abnormal scenarios)
│   ├── model.py             # Compact MLP Autoencoder (3->8->2->8->3) & MinMax scaler
│   ├── train.py             # Normal-only training & validation-percentile threshold
│   ├── evaluate.py          # Scenario testing, Accuracy/Precision/Recall/FPR & plots
│   ├── profiler.py          # Model size, RAM, CPU, latency, and parameter profiling
│   └── esp32_prep.py        # Float32/INT8 TFLite conversion, TFLM op check, SRAM/Flash est.
├── data/                    # Generated simulated CSV datasets & metadata (on run)
├── models/                  # Saved Keras, TFLite Float32/INT8, scaler, threshold, model_data.h
└── outputs/                 # Evaluation reports, resource profile, ESP32 report, PNG plots
```

## Architecture Overview

1. **Simulated Sensor Stream (`src/data_generator.py`)**:
   - Generates 3 coupled channels: `temperature_c` (°C), `vibration_g` (g RMS), and `voltage_v` (V).
   - Normal operating data models realistic load-dependent coupling so the autoencoder learns the joint normal manifold.
   - Test data includes held-out normal samples and 4 abnormal scenarios: `sudden_temp_increase`, `abnormal_vibration`, `sudden_voltage_drop`, and `multiple_simultaneous` (including unusual cross-sensor combinations).
2. **TinyML Autoencoder (`src/model.py`, `src/train.py`)**:
   - Symmetric MLP Autoencoder: `Input(3) -> Dense(8, ReLU) -> Dense(2, ReLU) -> Dense(8, ReLU) -> Dense(3, Linear)`.
   - Trained **exclusively** on normal operating data using MSE reconstruction loss.
   - Anomaly threshold is calibrated from the **99th percentile** of reconstruction MSE on held-out normal validation data (no arbitrary thresholds).
3. **Evaluation & Profiling (`src/evaluate.py`, `src/profiler.py`)**:
   - Reports overall Accuracy, Precision, Recall, False-Positive Rate (FPR), and per-scenario detection rates.
   - Profiles parameter count, model file sizes, inference latency, process RSS / Python peak RAM, and single-core CPU utilization.
4. **ESP32-WROOM-32 Preparation (`src/esp32_prep.py`)**:
   - Exports Float32 and full-integer INT8 `.tflite` models plus `models/model_data.h` C++ byte array.
   - Verifies INT8 quantized detection metrics against the simulated test set.
   - Statically checks TFLite operators against TFLite Micro built-ins and estimates Flash/SRAM usage against ESP32-WROOM-32 limits (520 KB SRAM / ~320 KB usable DRAM, 4 MB Flash).
   - **Note**: Static checks do not replace on-device ESP32-WROOM-32 compilation and execution with `esp-tflite-micro`.

## Setup & Execution

```bash
# 1. Install dependencies
pip install -r requirements.txt

# 2. Run the complete reproducible pipeline
python main.py
```

## Generated Outputs

- `data/simulated_train_normal.csv`, `data/simulated_val_normal.csv`, `data/simulated_test_mixed.csv`, `data/dataset_metadata.json`
- `models/autoencoder.keras`, `models/autoencoder_fp32.tflite`, `models/autoencoder_int8.tflite`, `models/model_data.h`, `models/scaler.json`, `models/threshold.json`
- `outputs/evaluation_report.json`, `outputs/resource_profile.json`, `outputs/esp32_readiness_report.json`
- `outputs/reconstruction_error_by_scenario.png`, `outputs/sensor_space_predictions.png`
