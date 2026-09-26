// First power-up test for the ESP32-S3 IMU board.
// Board: "ESP32S3 Dev Module" in the Arduino ESP32 core.
//
// - blinks the status LED (GPIO2)
// - reports the BOOT/USER button (GPIO0, active low)
// - checks the ICM-42688-P WHO_AM_I and streams accel/gyro
//
// Note: U5 is mounted rotated 180 deg, so board X = -sensor X and board Y = -sensor Y.

#include <Wire.h>

constexpr int PIN_LED = 2;
constexpr int PIN_BTN = 0;
constexpr int PIN_SDA = 17;
constexpr int PIN_SCL = 18;

constexpr uint8_t IMU_ADDR = 0x68;        // AD0 low
constexpr uint8_t REG_WHO_AM_I = 0x75;    // should read 0x47
constexpr uint8_t REG_PWR_MGMT0 = 0x4E;
constexpr uint8_t REG_ACCEL_X1 = 0x1F;    // accel X,Y,Z then gyro X,Y,Z, 16-bit big-endian

// power-on defaults: +/-16 g and +/-2000 dps
constexpr float ACC_LSB_PER_G = 2048.0f;
constexpr float GYR_LSB_PER_DPS = 16.4f;

static uint8_t readReg(uint8_t reg) {
  Wire.beginTransmission(IMU_ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom(IMU_ADDR, (uint8_t)1);
  return Wire.available() ? Wire.read() : 0xFF;
}

static void writeReg(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(IMU_ADDR);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

static bool imuOk = false;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BTN, INPUT_PULLUP);
  delay(200);

  Wire.begin(PIN_SDA, PIN_SCL, 400000);
  uint8_t who = readReg(REG_WHO_AM_I);
  Serial.printf("WHO_AM_I = 0x%02X (%s)\n", who, who == 0x47 ? "ok" : "unexpected");
  imuOk = (who == 0x47);

  if (imuOk) {
    writeReg(REG_PWR_MGMT0, 0x0F);  // gyro + accel in low-noise mode
    delay(50);                       // gyro needs a moment after turn-on
  }
}

void loop() {
  static uint32_t last = 0;
  if (millis() - last < 200) return;
  last = millis();

  digitalWrite(PIN_LED, !digitalRead(PIN_LED));
  bool pressed = digitalRead(PIN_BTN) == LOW;

  if (!imuOk) {
    Serial.printf("btn=%d  imu not found\n", pressed);
    return;
  }

  Wire.beginTransmission(IMU_ADDR);
  Wire.write(REG_ACCEL_X1);
  Wire.endTransmission(false);
  Wire.requestFrom(IMU_ADDR, (uint8_t)12);
  int16_t raw[6];
  for (int i = 0; i < 6; i++) {
    uint8_t hi = Wire.read(), lo = Wire.read();
    raw[i] = (int16_t)((hi << 8) | lo);
  }

  // sensor frame -> board frame (180 deg about Z)
  float ax = -raw[0] / ACC_LSB_PER_G, ay = -raw[1] / ACC_LSB_PER_G, az = raw[2] / ACC_LSB_PER_G;
  float gx = -raw[3] / GYR_LSB_PER_DPS, gy = -raw[4] / GYR_LSB_PER_DPS, gz = raw[5] / GYR_LSB_PER_DPS;

  Serial.printf("btn=%d  acc[g] %6.2f %6.2f %6.2f  gyro[dps] %7.1f %7.1f %7.1f\n",
                pressed, ax, ay, az, gx, gy, gz);
}
