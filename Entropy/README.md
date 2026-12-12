# Entropy — Android Companion & Web Engineer Console

The `Entropy/` directory houses the two user-facing telemetry applications that pair with the ESP32 BlackBox AI ECU.

## 1. Android BLE Companion App (`app/`)
- **Tech Stack**: Kotlin, Jetpack Compose (Material 3), Android BLE GATT (`BLUETOOTH_SCAN` / `BLUETOOTH_CONNECT`), Coroutines.
- **Screens**:
  - `EntropyDashboardScreen`: Real-time 5-channel ECU health, MSE gauge, and severity grade.
  - `BleManagerScreen`: BLE device discovery, connection lifecycle, and GATT framing.
  - `ChartsScreen`: Interactive MSE oscilloscope (`MseOscilloscopeChart`) and sensor trends.
  - `AiConsoleScreen`: Offline Neuro-Symbolic Q&A terminal over BLE NUS.
  - `FaultHistoryScreen`, `SensorDetailScreen`, `TelemetryDetailScreen`, `SettingsCalibrationScreen`.
- **Build**:
  ```bash
  # Configure Android SDK path in local.properties (gitignored), e.g.:
  # sdk.dir=D:\\AndroidSDK
  ./gradlew assembleDebug
  ./gradlew test
  ```

## 2. Web Engineer Dashboard (`web/`)
- **Tech Stack**: React 19, TypeScript, Vite 6, `@supabase/supabase-js`.
- **Views**:
  - `LiveDashboardView`: Real-time session selector and live telemetry cards.
  - `ChartsView`: Multi-channel time-windowed charts (`1M`, `5M`, `FULL`, `ALL`), MSE trend fill, and rolling temperature.
  - `FaultsView`: Recorded fault events and diagnostic reports.
  - `DeveloperView`: Supabase endpoint/key override, table row counts, and raw REST/Realtime query diagnostics.
- **Run Locally**:
  ```bash
  cd web
  npm install
  npm run dev
  ```
