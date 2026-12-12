# BlackBox AI — Firmware Build & Flash Guide

## Files in this sketch folder

| File | Purpose |
|---|---|
| `blackbox_firmware.ino` | Main Arduino sketch — AI inference + BLE |
| `blackbox_config.h` | Frozen constants (threshold, arena size, BLE UUIDs) |
| `model_data_v2.h` | INT8 TFLite flatbuffer (copy from `models/v2/`) |
| `scaler_v2.h` | MinMax scaler constants (copy from `models/v2/`) |

Before compiling, copy the two generated headers:
```
copy models\v2\model_data_v2.h  firmware\blackbox_firmware\model_data_v2.h
copy models\v2\scaler_v2.h      firmware\blackbox_firmware\scaler_v2.h
```

---

## Arduino IDE setup

### Board package
1. Open **File → Preferences**
2. Add to Additional Boards Manager URLs:
   ```
   https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
   ```
3. Open **Tools → Board → Boards Manager**, search `esp32`, install **esp32 by Espressif Systems** (≥ 2.0.14)
4. Select **Tools → Board → ESP32 Arduino → ESP32 Dev Module**

### Board settings
| Setting | Value |
|---|---|
| Board | ESP32 Dev Module |
| Upload Speed | 921600 |
| CPU Frequency | 240 MHz |
| Flash Frequency | 80 MHz |
| Flash Mode | QIO |
| Flash Size | 4MB (32Mb) |
| Partition Scheme | **Default 4MB with spiffs (1.2MB APP/1.5MB SPIFFS)** |
| Core Debug Level | None |
| PSRAM | Disabled |

> The firmware will fit comfortably in the 1.2 MB app partition.
> If you later add OTA or use `Huge APP (3MB No OTA)` partition, increase kTensorArenaSize only after measuring `interpreter->arena_used_bytes()` on boot.

### Required library
Install via **Tools → Manage Libraries**:
- Search `TensorFlow Lite Micro` → install **TensorFlow Lite Micro for ESP32** (or equivalent)
  - Tested with: `arduino-esp32-tflite` by tanakamasayuki
  - Alternative: search `EloquentTinyML` for a precompiled bundle

BLE is built into the esp32 board package — no separate install needed.

---

## First flash

```
Tools → Port → (select your ESP32 COM port)
Sketch → Upload
```

Open **Tools → Serial Monitor** at **115200 baud**. You should see:
```
========================================
 BlackBox AI — boot #1
========================================
[MEM] pre-TFLM — free heap: 290xxx bytes  min-free: 290xxx bytes
[AI] Model loaded OK. Arena used: xxxx bytes / 16384 available
[AI] Input  tensor: [1, 3]  dtype=9  scale=0.003703  zp=-128
[AI] Output tensor: [1, 3]  dtype=9  scale=0.003703  zp=-128
[AI] Anomaly threshold: 0.008533
[MEM] post-TFLM — free heap: 2xxxxx bytes  ...
[BLE] Advertising as: BlackBox ESP32
[SYS] Setup complete — entering main loop
[AI] temp=42.31 vib=0.3814 volt=15.72 | mse=0.001234 | NORMAL | 12 µs
...
```

**Accept criteria for T02 (model loading):**
- No `FATAL` lines in Serial output
- `Arena used` is less than `16384`
- Input/output tensor dtype = 9 (INT8)

**Accept criteria for T07 (free heap):**
- Free heap after setup > 100,000 bytes

---

## T01 — Boot stability test (50 restarts)

The boot counter is stored in RTC memory. Run this test after the first successful flash:

```
// In Serial Monitor, press the RST button on the ESP32 50 times.
// After 50 presses, Serial Monitor should show boot #50 with no crash.
```

Expected: `boot #50` appears with no restart loop or panic trace.

---

## T06 — Latency validation on hardware

Look for lines like:
```
[AI] temp=... | mse=... | NORMAL | 14 µs
```

The `µs` value is the `Invoke()` duration. Record 100 consecutive values and compute P95.
Target: P95 < 50,000 µs (50 ms). Typical ESP32 at 240 MHz: **10–30 µs** for this model.

---

## T08 / T09 — BLE test with nRF Connect

1. Install **nRF Connect** on Android
2. Scan → find `BlackBox ESP32`
3. Connect → open the Nordic UART Service (UUID `6E400001-...`)
4. Enable notifications on TX characteristic (`6E400003-...`)
5. You should receive JSON every ~1 second:
   ```json
   {"temperature":42.31,"vibration":0.3814,"voltage":15.72,"mse":0.001234,"status":"NORMAL","latency_us":14,"boot":1}
   ```
6. Disconnect the phone — the ESP32 should restart advertising within 1 second (T09).
7. Reconnect — notifications resume.

---

## T10 — Power measurement

Use a USB current meter (e.g. UM25C) between USB power and ESP32 dev board.

| State | How to measure | Expected range (chip only) |
|---|---|---|
| Idle (BLE advertising) | Normal operation, no phone | 80–120 mA at 5V USB |
| AI active | Measure during Serial log spam | +2–5 mA over idle |
| BLE connected | Phone connected, notifications flowing | 100–140 mA |
| Combined | All above together | 100–150 mA |

> These are whole-board USB figures (includes LDO, USB chip, LEDs).
> Pure ESP32 chip at 240 MHz + BLE = ~120 mA per datasheet.

---

## T12 — 2-hour continuous run

Leave the firmware running with Serial Monitor open. After 2 hours:
- No `panic` or watchdog reset in Serial log
- Boot counter has NOT incremented (stayed at 1)
- Free heap `min-free` value remains > 100,000 bytes throughout

---

## Connecting real sensors (after prototype phase)

Replace `sensor_read_simulated()` in the `.ino` file:

| Sensor | Suggested part | Interface |
|---|---|---|
| Temperature | DS18B20 or NTC thermistor | 1-Wire / ADC |
| Vibration | MPU-6050 (accelerometer RMS) | I2C |
| Voltage | Resistor divider + INA219 | ADC / I2C |

Set `#define BLACKBOX_SIMULATED_SENSORS 0` in `blackbox_config.h` and implement:
```cpp
SensorReading sensor_read_real() {
    SensorReading r;
    r.temperature_c = read_ds18b20();      // your driver
    r.vibration_g   = read_mpu6050_rms();  // your driver
    r.voltage_v     = read_ina219_v();     // your driver
    r.valid         = (r.temperature_c > -40 && r.vibration_g >= 0 && r.voltage_v > 0);
    return r;
}
```

Re-run `validate_esp32.py` after any driver changes — the Python model is the reference.
