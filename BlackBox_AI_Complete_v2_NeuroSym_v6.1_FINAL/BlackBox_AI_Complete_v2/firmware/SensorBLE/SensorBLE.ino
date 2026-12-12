/*
 * SensorBLE.ino
 * ─────────────────────────────────────────────────────────────────────────────
 * Reads MAX6675 (thermocouple), voltage divider on ADC34, and MPU6050
 * then streams a JSON packet over BLE every 500 ms using NimBLE Nordic UART
 * Service (NUS) — compatible with nRF Connect, Serial Bluetooth Terminal, and
 * the BlackBox companion app.
 *
 * Hardware wiring (ESP32-WROOM-32):
 *   MAX6675  SCK → GPIO18   CS → GPIO5    SO → GPIO19
 *   MPU6050  SDA → GPIO21   SCL → GPIO22  (I2C address 0x68)
 *   Voltage  ADC → GPIO34   (through a 5:1 resistor divider → ~16.5 V max)
 *
 * BLE Nordic UART Service (NUS):
 *   Service  UUID: 6E400001-B5A3-F393-E0A9-E50E24DCCA9E
 *   TX (phone RX): 6E400003-B5A3-F393-E0A9-E50E24DCCA9E  (NOTIFY)
 *   RX (phone TX): 6E400002-B5A3-F393-E0A9-E50E24DCCA9E  (WRITE)
 *
 * Phone apps:
 *   Android: "Serial Bluetooth Terminal" or "nRF Connect"
 *   iOS:     "nRF Toolbox" (UART mode) or "LightBlue"
 *
 * JSON output format (one packet per 500 ms, newline-terminated):
 *   {"ts":1234,"temp_c":87.25,"voltage_v":13.82,"mpu":true,
 *    "ax":0.01,"ay":0.00,"az":1.00,
 *    "gx":0.1,"gy":-0.2,"gz":0.0}
 *
 * Library required: NimBLE-Arduino  (install via Arduino Library Manager)
 * ─────────────────────────────────────────────────────────────────────────────
 */

#include <Arduino.h>
#include <Wire.h>
#include <NimBLEDevice.h>

// ─── Pin definitions ─────────────────────────────────────────────────────────
#define SCK_PIN   18
#define CS_PIN     5
#define SO_PIN    19
#define VOLT_PIN  34
#define V_CAL  1.00f   // Fine-tune multiplier after measuring real battery voltage

// ─── BLE configuration (Nordic UART Service) ─────────────────────────────────
#define BLE_DEVICE_NAME   "BLACKBOX_ESP32"
#define NUS_SERVICE_UUID  "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define NUS_CHAR_TX_UUID  "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"   // ESP32 → phone
#define NUS_CHAR_RX_UUID  "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"   // phone → ESP32
#define BLE_MTU           247

// ─── Timing ──────────────────────────────────────────────────────────────────
#define SAMPLE_INTERVAL_MS  500UL   // 2 Hz — matches main AI firmware cadence

// ─── BLE global state ────────────────────────────────────────────────────────
static NimBLECharacteristic* g_tx_char   = nullptr;
static NimBLECharacteristic* g_rx_char   = nullptr;
static bool                  g_connected = false;
static bool                  g_subscribed = false;

// Last incoming command from phone (plain text, NL-terminated)
static char    g_rx_cmd[128] = {};
static bool    g_rx_ready    = false;
portMUX_TYPE   g_mux         = portMUX_INITIALIZER_UNLOCKED;

// ─── BLE server callbacks ─────────────────────────────────────────────────────
class ServerCB : public NimBLEServerCallbacks {
    void onConnect(NimBLEServer*, NimBLEConnInfo&) override {
        portENTER_CRITICAL(&g_mux);
        g_connected  = true;
        g_subscribed = false;
        portEXIT_CRITICAL(&g_mux);
        Serial.println("[BLE] Phone connected.");
    }
    void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int) override {
        portENTER_CRITICAL(&g_mux);
        g_connected  = false;
        g_subscribed = false;
        portEXIT_CRITICAL(&g_mux);
        Serial.println("[BLE] Phone disconnected — restarting advertising.");
        NimBLEDevice::getAdvertising()->start();
    }
};

// ─── RX characteristic callbacks (phone → ESP32) ─────────────────────────────
class RxCB : public NimBLECharacteristicCallbacks {
    void onWrite(NimBLECharacteristic* ch, NimBLEConnInfo&) override {
        const NimBLEAttValue val = ch->getValue();
        if (val.size() == 0 || val.size() >= sizeof(g_rx_cmd)) return;
        portENTER_CRITICAL(&g_mux);
        memcpy(g_rx_cmd, val.data(), val.size());
        g_rx_cmd[val.size()] = '\0';
        g_rx_ready = true;
        portEXIT_CRITICAL(&g_mux);
    }
    void onSubscribe(NimBLECharacteristic*, NimBLEConnInfo&, uint16_t subVal) override {
        portENTER_CRITICAL(&g_mux);
        g_subscribed = (subVal != 0);
        portEXIT_CRITICAL(&g_mux);
        Serial.printf("[BLE] Subscription: %s\n", subVal ? "ON" : "OFF");
    }
};

static ServerCB g_server_cb;
static RxCB     g_rx_cb;

// ─── MAX6675 bit-bang SPI ──────────────────────────────────────────────────────
// Returns temperature in °C, or -1.0f if thermocouple is open (disconnected).
float readMAX6675() {
    uint16_t v = 0;
    digitalWrite(CS_PIN, LOW);
    delayMicroseconds(2);
    for (int i = 15; i >= 0; i--) {
        digitalWrite(SCK_PIN, HIGH);
        delayMicroseconds(2);
        if (digitalRead(SO_PIN)) v |= static_cast<uint16_t>(1U << i);
        digitalWrite(SCK_PIN, LOW);
        delayMicroseconds(2);   
    }
    digitalWrite(CS_PIN, HIGH);
    // Bit 2 (D2) is the fault bit — set means open thermocouple
    if (v & 0x0004) return -1.0f;
    return static_cast<float>(v >> 3) * 0.25f;
}

// ─── Voltage divider (GPIO34) ─────────────────────────────────────────────────
// Averages 10 ADC samples. Formula: Vout = (adc/4095)*3.3 * divider_ratio
// Default divider_ratio = 5.0  (e.g. 40 kΩ + 10 kΩ → reads up to ~16.5 V).
// Adjust V_CAL to match a known-good multimeter reading.
float readVoltage() {
    uint32_t adc = 0;
    for (uint8_t i = 0; i < 10; i++) {
        adc += static_cast<uint32_t>(analogRead(VOLT_PIN));
        delay(2);
    }
    // (sum / 10 / 4095) * 3.3 V * 5.0 divider = sum * 0.00040293
    return (static_cast<float>(adc) * 0.00040293f) * V_CAL;
}

// ─── MPU6050 raw I2C burst read ───────────────────────────────────────────────
// Fills ax/ay/az in g (±2 g range → LSB = 16384), gx/gy/gz in °/s (LSB = 131).
// Returns true if 14 bytes were received successfully.
bool readMPU6050(float* ax, float* ay, float* az,
                 float* gx, float* gy, float* gz) {
    Wire.beginTransmission(0x68);
    Wire.write(0x3B);   // ACCEL_XOUT_H register
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(static_cast<uint8_t>(0x68),
                         static_cast<uint8_t>(14),
                         static_cast<bool>(true)) != 14) return false;

    int16_t raw[7];
    for (uint8_t i = 0; i < 7; i++) {
        raw[i] = static_cast<int16_t>((Wire.read() << 8) | Wire.read());
    }
    // raw[3] is temperature — skip
    *ax = raw[0] / 16384.0f;
    *ay = raw[1] / 16384.0f;
    *az = raw[2] / 16384.0f;
    *gx = raw[4] / 131.0f;
    *gy = raw[5] / 131.0f;
    *gz = raw[6] / 131.0f;
    return true;
}

// ─── BLE notify helper ────────────────────────────────────────────────────────
// Sends `payload` (NUL-terminated) in MTU-sized chunks over BLE NOTIFY.
// Each chunk is sent immediately (no queuing) — suitable for 500 ms cadence.
void bleSend(const char* payload) {
    if (!g_connected || !g_subscribed || !g_tx_char) return;

    const size_t total  = strlen(payload);
    const size_t mtu    = static_cast<size_t>(NimBLEDevice::getMTU());
    const size_t chunk  = (mtu > 3U) ? (mtu - 3U) : 20U;
    size_t offset = 0;

    while (offset < total) {
        const size_t len = ((total - offset) < chunk) ? (total - offset) : chunk;
        g_tx_char->setValue(
            reinterpret_cast<const uint8_t*>(payload + offset), len);
        if (!g_tx_char->notify()) break;   // abort on first failure
        offset += len;
        if (offset < total) delay(10);     // small inter-chunk gap
    }
}

// ─── SETUP ────────────────────────────────────────────────────────────────────
void setup() {
    Serial.begin(115200);
    while (!Serial && millis() < 1000) {}

    // MAX6675 GPIO
    pinMode(CS_PIN,  OUTPUT);
    pinMode(SCK_PIN, OUTPUT);
    pinMode(SO_PIN,  INPUT);
    digitalWrite(CS_PIN,  HIGH);
    digitalWrite(SCK_PIN, LOW);

    // ADC resolution (ESP32 supports 12-bit)
    analogReadResolution(12);

    // MPU6050 — wake from sleep
    Wire.begin(21, 22);
    Wire.setClock(400000);
    Wire.beginTransmission(0x68);
    Wire.write(0x6B);   // PWR_MGMT_1
    Wire.write(0x00);   // Clear sleep bit
    uint8_t err = Wire.endTransmission();
    if (err == 0) {
        // Set accelerometer range ±2 g (register 0x1C = 0x00)
        Wire.beginTransmission(0x68);
        Wire.write(0x1C); Wire.write(0x00);
        Wire.endTransmission();
        // Set gyro range ±250 °/s (register 0x1B = 0x00)
        Wire.beginTransmission(0x68);
        Wire.write(0x1B); Wire.write(0x00);
        Wire.endTransmission();
        // DLPF 44 Hz bandwidth (register 0x1A = 0x03)
        Wire.beginTransmission(0x68);
        Wire.write(0x1A); Wire.write(0x03);
        Wire.endTransmission();
        Serial.println("[SENSOR] MPU6050 OK.");
    } else {
        Serial.printf("[SENSOR] MPU6050 not found (I2C err %u).\n", err);
    }

    // ── NimBLE setup ────────────────────────────────────────────────────────
    NimBLEDevice::init(BLE_DEVICE_NAME);
    NimBLEDevice::setMTU(BLE_MTU);

    NimBLEServer* server = NimBLEDevice::createServer();
    server->setCallbacks(&g_server_cb);

    NimBLEService* svc = server->createService(NUS_SERVICE_UUID);

    g_tx_char = svc->createCharacteristic(NUS_CHAR_TX_UUID, NIMBLE_PROPERTY::NOTIFY);
    g_rx_char = svc->createCharacteristic(
        NUS_CHAR_RX_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);
    g_rx_char->setCallbacks(&g_rx_cb);
    g_tx_char->setCallbacks(&g_rx_cb);   // subscribe callback lives here

    svc->start();

    NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
    adv->addServiceUUID(NUS_SERVICE_UUID);
    adv->setName(BLE_DEVICE_NAME);
    adv->enableScanResponse(true);
    adv->start();

    Serial.printf("[BLE] Advertising as '%s'. Connect with nRF Connect or Serial BT Terminal.\n",
                  BLE_DEVICE_NAME);
    Serial.println("[BLE] Subscribing to TX characteristic enables data stream.");
}

// ─── LOOP ─────────────────────────────────────────────────────────────────────
void loop() {
    static uint32_t last_sample_ms = 0;
    const  uint32_t now_ms = millis();

    // ── Handle incoming command from phone ────────────────────────────────
    bool cmd_ready = false;
    char cmd_copy[128] = {};
    portENTER_CRITICAL(&g_mux);
    if (g_rx_ready) {
        memcpy(cmd_copy, g_rx_cmd, sizeof(cmd_copy));
        g_rx_ready = false;
        cmd_ready  = true;
    }
    portEXIT_CRITICAL(&g_mux);

    if (cmd_ready) {
        Serial.printf("[RX] Phone sent: %s\n", cmd_copy);
        // Simple echo acknowledgment back to phone
        char ack[64];
        snprintf(ack, sizeof(ack), "{\"type\":\"ack\",\"cmd\":\"%s\"}\n", cmd_copy);
        bleSend(ack);
    }

    // ── 500 ms sensor sample + BLE stream ────────────────────────────────
    if (static_cast<uint32_t>(now_ms - last_sample_ms) < SAMPLE_INTERVAL_MS) return;
    last_sample_ms = now_ms;

    // 1. Temperature
    const float temp = readMAX6675();
    const bool  temp_ok = (temp >= 0.0f);

    // 2. Voltage
    const float volt = readVoltage();

    // 3. Accel + Gyro
    float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0;
    const bool mpu_ok = readMPU6050(&ax, &ay, &az, &gx, &gy, &gz);

    // 4. Build JSON — matches original user format, adds newline terminator
    char buf[256];
    char t_str[10];
    if (temp_ok) {
        dtostrf(temp, 1, 2, t_str);
    } else {
        strcpy(t_str, "null");
    }

    const int n = snprintf(buf, sizeof(buf),
        "{\"ts\":%lu,\"temp_c\":%s,\"voltage_v\":%.2f,\"mpu\":%s,"
        "\"ax\":%.3f,\"ay\":%.3f,\"az\":%.3f,"
        "\"gx\":%.1f,\"gy\":%.1f,\"gz\":%.1f}\n",
        static_cast<unsigned long>(now_ms),
        t_str, volt, mpu_ok ? "true" : "false",
        ax, ay, az,
        gx, gy, gz
    );

    if (n > 0 && static_cast<size_t>(n) < sizeof(buf)) {
        // Always print to Serial (useful for USB debugging)
        Serial.print(buf);
        // Stream over BLE if phone is subscribed
        bleSend(buf);
    }
}
