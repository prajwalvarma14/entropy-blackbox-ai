# System Architecture — Entropy / BlackBox AI

This document provides a structured technical reference of all subsystems, model topologies, firmware interfaces, BLE protocols, and cloud schemas in the repository.

---

## 1. Architectural Evolution

1. **Phase 1 — IBM Bob Initial Foundation (`BlackBox_AI/`)**:
   - Established the modular `src/` TinyML pipeline (`config.py`, `data_generator.py`, `model.py`, `train.py`, `evaluate.py`, `profiler.py`, `esp32_prep.py`) for a 3-channel autoencoder (`temperature_c`, `vibration_g`, `voltage_v`), plus IBM Bob design specifications under [`BlackBox_AI/.bob/artifacts/`](./BlackBox_AI/.bob/artifacts/).
   - Validated real sensor data acquisition and ESP32 communication via `collect_temperature.py`, `improved_collect_temperature.py`, `validate_esp32.py`, and `experiment2.py`–`experiment5d.py`.
2. **Phase 2 — Production Edge AI & Neuro-Symbolic v6.1 (`BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/`)**:
   - Expanded to **5 automotive ECU features** (`temperature_c`, `vibration_g`, `accel_mag_g`, `voltage_v`, `current_a`) calibrated for a **12V car domain** (`scaler_v2.h`).
   - Replaced TFLite Micro runtime overhead with **bare-metal INT8 C++ inference** combining a Masked Denoising Autoencoder, Supervised 8-Class Fault Classifier, and 8D Latent Mahalanobis detector.
   - Integrated an offline **Neuro-Symbolic QA Engine** (`BM25+` + `SimHash-128` + Anti-Hallucination Gate + `NanoLM`).
3. **Phase 3 — Companion & Cloud Stack (`Entropy/`)**:
   - Built the native **Kotlin / Jetpack Compose Android App** for BLE GATT telemetry, on-device charts, calibration, and Supabase batch sync.
   - Built the **React 19 / TypeScript / Vite Engineer Web Console** for live Supabase REST & Realtime inspection.

---

## 2. Edge TinyML & Sensor Fusion Pipeline

### 2.1 Sensor Feature Vector & Hardware Mapping
Defined in [`src/config.py`](./BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/BlackBox_AI_Complete_v2/src/config.py) and [`blackbox_config.h`](./BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/BlackBox_AI_Complete_v2/firmware/BlackBox_Firmware/blackbox_config.h):

| Index | Feature | Hardware Sensor | Bus / GPIO (ESP32-WROOM-32) | Sample Interval | Normal Range |
| :---: | :--- | :--- | :--- | :---: | :--- |
| `0` | `temperature_c` | `MAX6675` Thermocouple | SPI (`SCK=18`, `CS=5`, `SO=19`) | `250 ms` (4 Hz) | `60.0 – 100.0 °C` |
| `1` | `vibration_g` | `MPU6050` IMU RMS | I2C `0x68` (`SDA=21`, `SCL=22`) | `20 ms` (50 Hz) | `0.00 – 0.70 g` |
| `2` | `accel_mag_g` | `MPU6050` Total Accel Mag | I2C `0x68` (`SDA=21`, `SCL=22`) | `20 ms` (50 Hz) | `0.85 – 1.15 g` |
| `3` | `voltage_v` | `INA219` (+ GPIO34 fallback) | I2C `0x40` (`SDA=21`, `SCL=22`) | `100 ms` (10 Hz) | `12.6 – 14.8 V` |
| `4` | `current_a` | `INA219` Shunt Sensor | I2C `0x40` (`SDA=21`, `SCL=22`) | `100 ms` (10 Hz) | `0.5 – 20.0 A` |

### 2.2 Dual-Model Bare-Metal INT8 Topology
- **Model 1 — Masked Denoising Autoencoder**: `5 -> 24 -> 8 -> 24 -> 5` (`1,112` weight bytes, anomaly threshold `0.00949625` MSE at `99.5th` validation percentile).
- **Model 2 — Supervised Temporal Fault Classifier**: `10 -> 32 -> 20 -> 8` (`1,600` weight bytes) classifying:
  `normal`, `engine_overheat`, `wheel_vibration`, `battery_low`, `electrical_overcurrent`, `suspension_shock`, `multiple_simultaneous`, `gradual_thermal_drift`.
- **Model 3 — 8D Latent Mahalanobis Scorer**: `latent_threshold = 4.230824` computed over the 8-dimensional bottleneck representation.
- **Runtime Footprint**: `2,712` total weight bytes; `AI_TENSOR_ARENA_BYTES = 64` bytes stack scratch (`2 x 32` `int8` buffers).

### 2.3 Compound Sensor Fusion (`ai_fusion.h`) & Grading
- **MSE Severity Grading** (`MSE / AI_ANOMALY_THRESHOLD`):
  - `< 1.0x`: `NORMAL` | `1.0–1.5x`: `LOW` | `1.5–3.0x`: `MEDIUM` | `3.0–6.0x`: `HIGH` | `> 6.0x`: `CRITICAL`
- **Compound Fault Rules**:
  - `THERMAL+VIBRATION`, `BATTERY+ALTERNATOR`, `THERMAL+ELECTRICAL`, `SUSPENSION_SHOCK`, `POWER_ANOMALY`.
- **Self-Test & Watchdog**: Boot self-test on `[75°C, 0.08g, 1.0g, 13.9V, 6.5A]`; watchdog detects frozen/NaN/error frames and triggers re-init recovery.

---

## 3. Neuro-Symbolic Offline Engine (v6.1)

Executed in [`assistant_engine.cpp`](./BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/BlackBox_AI_Complete_v2/firmware/BlackBox_Firmware/assistant_engine.cpp), [`nano_lm_engine.cpp`](./BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/BlackBox_AI_Complete_v2/firmware/BlackBox_Firmware/nano_lm_engine.cpp), and [`neurosym_vault.h`](./BlackBox_AI_Complete_v2_NeuroSym_v6.1_FINAL/BlackBox_AI_Complete_v2/firmware/BlackBox_Firmware/neurosym_vault.h):

1. **Intent & Telemetry Commands**: 41 deterministic ECU commands (sensor readouts, X-AI explanations, NVS calibration, fusion, watchdog, and car diagnostics).
2. **Hybrid Vault Retrieval**:
   - Lexical **BM25+** (`k1 = 1.4`, `b = 0.7`, query-term boost `q_boost = 3`) weighted at `alpha_bm25 = 0.78`.
   - Structural **SimHash-128** similarity weighted at `beta_simhash = 0.22`.
   - **Coverage Floor** (`0.2`) + 1-hit weak-IDF penalty (`* 0.60`).
   - **Anti-Hallucination Gate** (`threshold = 0.54`): rejects out-of-domain queries instead of fabricating answers (`0.0%` OOD FPR across 20 hard negatives; `100%` across 300-OOD & Batch-4 OOD test batteries).
3. **NanoLM Fallback / Export**: Compact weights (`rag_flash_bytes = 193,140`, `gpt_exported_flash_bytes = 309,443`, `501,888` GPT parameters).

---

## 4. Mobile & Web Telemetry Stack (`Entropy/`)

### 4.1 Android App (`Entropy/app/`)
- **Stack**: Kotlin `2.2.10`, Jetpack Compose BOM `2026.02.01`, Material 3, `minSdk 24` / `targetSdk 37`.
- **BLE & Framing**: `BlePermissions`, `EntropyController`, `EspTelemetryParser` (unit-tested in `EspTelemetryFramerTest.kt`).
- **UI Routes (`EntropyRoute`)**: `Dashboard`, `BleManager`, `Charts`, `AiConsole`, `FaultHistory`, `SettingsCalibration`, `TelemetryDetail`, `SensorDetail`.
- **Cloud Sync**: `SupabaseSyncManager` batches telemetry every `5,000 ms` over HTTPS REST to Supabase.

### 4.2 Web Engineer Console (`Entropy/web/`)
- **Stack**: React `19.0.0`, TypeScript `5.7.2`, Vite `6.0.5`, `@supabase/supabase-js` `2.120.0`.
- **Views**: `LiveDashboardView`, `ChartsView`, `FaultsView`, `DeveloperView`.
- **Supabase Tables**:
  - `ecu_sessions` (device metadata, firmware version, NVS threshold, boot count)
  - `telemetry_samples` (`temperature_c`, `voltage_v`, `vibration_g`, `accel_mag_g`, `current_a`, `power_w`, `mse`, `mse_ratio`)
  - `fault_events`
  - `diagnostic_reports`

> **Security Note**: Client credentials in [`SupabaseConfig.kt`](./Entropy/app/src/main/java/com/example/entropy/data/SupabaseConfig.kt) and [`supabase.ts`](./Entropy/web/src/config/supabase.ts) use a Supabase publishable key (`sb_publishable_...`). Ensure Supabase Row Level Security (RLS) policies remain enabled on all four tables for production deployments.
