#include <Wire.h>

#define SCK_PIN 18
#define CS_PIN  5
#define SO_PIN  19
#define VOLT_PIN 34
#define V_CAL 1.00f

float readMAX6675() {
  uint16_t v = 0;
  digitalWrite(CS_PIN, LOW);
  delayMicroseconds(2);
  for (int i = 15; i >= 0; i--) {
    digitalWrite(SCK_PIN, HIGH);
    delayMicroseconds(2);
    if (digitalRead(SO_PIN)) v |= (1 << i);
    digitalWrite(SCK_PIN, LOW);
    delayMicroseconds(2);
  }
  digitalWrite(CS_PIN, HIGH);
  return (v & 0x4) ? -1.0f : (v >> 3) * 0.25f;
}

void setup() {
  Serial.begin(115200);
  pinMode(CS_PIN, OUTPUT);
  pinMode(SCK_PIN, OUTPUT);
  pinMode(SO_PIN, INPUT);
  digitalWrite(CS_PIN, HIGH);
  analogReadResolution(12);

  Wire.begin(21, 22);
  Wire.beginTransmission(0x68);
  Wire.write(0x6B);
  Wire.write(0);
  Wire.endTransmission();
}

void loop() {
  float temp = readMAX6675();

  uint16_t adc = 0;
  for (uint8_t i = 0; i < 10; i++) {
    adc += analogRead(VOLT_PIN);
    delay(2);
  }
  float volt = (adc * 0.00040293f) * V_CAL; // (adc / 10 / 4095) * 3.3 * 5.0

  int16_t raw[7] = {0};
  bool mpu = false;
  Wire.beginTransmission(0x68);
  Wire.write(0x3B);
  Wire.endTransmission(false);
  if (Wire.requestFrom(0x68, 14, true) == 14) {
    mpu = true;
    for (uint8_t i = 0; i < 7; i++) raw[i] = (Wire.read() << 8) | Wire.read();
  }

  char tStr[8];
  if (temp < 0) strcpy(tStr, "null");
  else dtostrf(temp, 1, 2, tStr);

  char buf[192];
  snprintf(buf, sizeof(buf),
    "{\"timestamp_ms\":%lu,\"temp_c\":%s,\"voltage_v\":%.2f,\"mpu_online\":%s,"
    "\"accel_g\":{\"x\":%.2f,\"y\":%.2f,\"z\":%.2f},"
    "\"gyro_dps\":{\"x\":%.1f,\"y\":%.1f,\"z\":%.1f}}",
    millis(), tStr, volt, mpu ? "true" : "false",
    raw[0] / 16384.0f, raw[1] / 16384.0f, raw[2] / 16384.0f,
    raw[4] / 131.0f, raw[5] / 131.0f, raw[6] / 131.0f
  );
  Serial.println(buf);

  delay(500);
}
