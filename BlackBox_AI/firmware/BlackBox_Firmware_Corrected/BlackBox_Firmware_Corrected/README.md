# BlackBox AI Firmware v2.1 — ESP32-WROOM-32 Car ECU Black-Box

## Overview
Production-ready TinyML anomaly detection system for a car ECU black-box.
5-feature INT8 autoencoder, offline NLP assistant, BLE telemetry, sensor fusion.

## What's New in v2.1

### AI Improvements
- **Real 12V Car Domain Scaler** (`scaler_v2.h`): ranges updated from simulated LiPo to real automotive:
  - Temperature: 25–110°C (cold-start to overheating engine)
  - Voltage: 11.5–14.8V (discharged battery to alternator charging)
  - Current: 0.5–25A (quiescent to full electrical load)
- **AI Boot Self-Test** (`ai_inference.cpp`): on boot runs inference on `[75°C, 0.08g, 1.0g, 13.9V, 6.5A]` and logs pass/fail with MSE
- **Manual Self-Test**: type `ai selftest` over Serial or BLE to re-run any time
- **Sensor Fusion Layer** (`ai_fusion.h`): detects compound faults that single-feature analysis misses:
  - `THERMAL+VIBRATION` — overheat + wheel/engine vibration together
  - `BATTERY+ALTERNATOR` — low voltage + high current simultaneously
  - `THERMAL+ELECTRICAL` — engine heat + current spike (fire risk)
  - `SUSPENSION_SHOCK` — accel spike + vibration (impact/blowout)
  - `POWER_ANOMALY` — computed power (V×I) outside normal bounds
- **Fusion Serial Command**: type `fusion` for a live compound-fault report
- **Config Knobs** (`blackbox_config.h`): `AI_SELF_TEST_ENABLED`, `AI_SELF_TEST_MSE_CEILING`, `ANOMALY_RATE_WINDOW`, `ANOMALY_RATE_ALERT_PCT`

### Simulation Improvements
- **3 New Sim Profiles** (all correct for 12V car domain):
  - `sim overheat` — engine temp 107–111°C only
  - `sim battery_low` — 12V battery at 10.1–10.7V
  - `sim overcurrent` — electrical short: 22–25A
- **Drift profile ramp** — drift factor now smoothly ramps over 60s for all features
- **Corrected normal voltages** — all profiles now use real car battery domain (12–14.4V)

### NLP Assistant (41 commands, up from 39)
- **`CMD_GET_WATCHDOG_STATUS`** — "watchdog status", "is AI healthy?"
- **`CMD_GET_FUSION_STATE`** — "sensor fusion", "compound fault", "coupling"

## Architecture
```
5 inputs → INT8 Autoencoder (5→16→4→16→5) → MSE → Grade → Trend → Fusion → Alert
```

## Features (5)
| # | Sensor | Hardware | Car Meaning |
|---|--------|----------|-------------|
| 0 | temperature_c | MAX6675 | Engine / coolant temperature |
| 1 | vibration_g | MPU6050 RMS | Engine / wheel vibration |
| 2 | accel_mag_g | MPU6050 mag | Suspension / road shock |
| 3 | voltage_v | INA219 | 12V car battery voltage |
| 4 | current_a | INA219 | Alternator / electrical load |

## Serial Commands
```
sim normal / anomaly / electrical / all / fault_temp / fault_vib / drift
sim overheat / battery_low / overcurrent
ai trace | ai diag on/off | ai selftest
events | ble | trend | fusion
calibrate start | calibrate abort | calibrate status
```

## BLE NLP Questions (41 total)
Car domain: `is it safe to drive` · `what is wrong` · `how to fix this` · `engine temperature` · `battery` · `why is car vibrating` · `electrical problem` · `show fault history` · `how urgent is this` · `full car report`

AI health: `watchdog status` · `sensor fusion` · `compound fault`

Tech: `status` · `AI status` · `confidence` · `severity` · `grade` · `trend` · `feature errors` · `sensor health` · `diagnostics` · `calibration`

## Setup & Deployment
1. **Simulate**: set `BLACKBOX_SIMULATED_SENSORS=1`, flash, test with serial commands
2. **Train model**: run `src/train.py` → generates `scaler_v2.h` + `threshold.json`
3. **Prepare firmware**: run `src/esp32_prep.py` → generates `model_data_v2.h`
4. **Update threshold**: paste value from `threshold.json` into `AI_ANOMALY_THRESHOLD_DEFAULT`
5. **Flash hardware**: set `BLACKBOX_SIMULATED_SENSORS=0`, flash ESP32-WROOM-32
6. **Calibrate**: type `calibrate start` over Serial after wiring sensors — threshold auto-saved to NVS
7. **Verify**: type `ai selftest` to confirm model is working on real hardware

## Files
See `MANIFEST.md` for complete file list.
