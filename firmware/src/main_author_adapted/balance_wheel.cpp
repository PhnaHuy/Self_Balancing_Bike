// =============================================================================
// balance_wheel — Điều khiển bánh đà theo góc MPU6050 (Arduino Uno R3)
// Dựa trên chương trình của tác giả; không Bluetooth, không encoder.
//
//   Nidec : D3 = PWM (đảo), D4 = DIR, D5 = BRAKE (HIGH = chạy, LOW = dừng)
//   MPU   : A4 = SDA, A5 = SCL. Góc = atan2(-ax, az), tốc độ góc = +gy
//   L298N : D6, D7, D8 giữ LOW (bánh sau đứng yên)
//   Servo : D9 giữ giữa
//
// Serial Monitor qua USB: 9600 baud, Newline
//   CAL       lấy điểm cân bằng (giữ xe đúng điểm cân bằng, đứng yên), tự lưu
//   GO        cho phép điều khiển; bánh đà chỉ chạy khi |góc| < 0.4 độ
//   X         tắt điều khiển, phanh
//   K1:<số>   hệ số góc          (PWM / độ)
//   K2:<số>   hệ số tốc độ góc   (PWM / (độ/s))
//   SIGN      đảo chiều đáp ứng của bánh đà
//   SAVE      lưu K1, K2, SIGN, điểm cân bằng
//   P         in thông số
// =============================================================================
#include <Wire.h>
#include <EEPROM.h>
#include <Servo.h>

#define NIDEC_PWM     3
#define NIDEC_DIR     4
#define NIDEC_BRAKE   5
#define REAR_ENA      6
#define REAR_IN1      7
#define REAR_IN2      8
#define SERVO_PIN     9

#define MPU_ADDR      0x68
#define ACC_SIGN      -1.0f     // đã xác nhận bằng test_mpu6050 (FLIP = ON)
#define GYRO_LSB      131.0f    // thang ±250 độ/s

#define LOOP_US       10000UL
#define GYRO_AMOUNT   0.996f    // bộ lọc bù, như tác giả
#define GYRO_LPF      0.4f      // lọc tốc độ góc, như tác giả
#define ENGAGE_DEG    0.4f      // bắt đầu điều khiển, như tác giả
#define CUTOFF_DEG    10.0f     // ngắt, như tác giả
#define PWM_MAX       200
#define PRINT_MS      200UL
#define EE_MAGIC      0x5B

// Giá trị khởi đầu thận trọng. Tương đương của tác giả khoảng K1=115, K2=7.5,
// nhưng tác giả có thêm encoder nên không bảo đảm dùng được trên xe này.
float K1 = 40.0f;
float K2 = 3.0f;

struct Stored {
  uint8_t magic;
  float   offset;
  float   k1;
  float   k2;
  int8_t  sign;
};

Servo steering;

int8_t   wheelSign   = 1;
float    angleOffset = 0;
float    gyroBias    = 0;
float    filtAngle   = 0;     // góc đã lọc, chưa trừ offset
float    gyroFilt    = 0;
float    robotAngle  = 0;
bool     calibrated  = false;
bool     enabled     = false; // đã gõ GO
bool     vertical    = false; // đang điều khiển
int      motorCmd    = 0;
uint32_t lastLoopUs  = 0;
uint32_t lastPrintMs = 0;
char     rxBuf[20];
uint8_t  rxLen = 0;

// ---------------- Motor ----------------
void Motor1_control(int sp) {
  sp = constrain(sp, -PWM_MAX, PWM_MAX);
  digitalWrite(NIDEC_DIR, sp > 0 ? LOW : HIGH);
  analogWrite(NIDEC_PWM, 255 - abs(sp));
}

void motorStop() {
  digitalWrite(NIDEC_BRAKE, LOW);
  Motor1_control(0);
  motorCmd = 0;
}

// ---------------- MPU6050 ----------------
bool writeReg(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool mpuInit() {
  bool ok = writeReg(0x6B, 0x01);   // đánh thức
  delay(100);
  ok = ok && writeReg(0x1A, 0x03);  // lọc thông thấp khoảng 42Hz
  ok = ok && writeReg(0x1B, 0x00);  // gyro ±250
  ok = ok && writeReg(0x1C, 0x00);  // accel ±2g
  delay(100);
  return ok;
}

bool mpuRead(float &accAngle, float &gyroRaw) {
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)MPU_ADDR, (uint8_t)14) != 14) return false;

  int16_t v[7];                     // ax, ay, az, nhiệt độ, gx, gy, gz
  for (uint8_t i = 0; i < 7; i++) {
    uint8_t hi = Wire.read();
    uint8_t lo = Wire.read();
    v[i] = (int16_t)(((uint16_t)hi << 8) | lo);
  }
  if (v[0] == 0 && v[1] == 0 && v[2] == 0) return false;  // cảm biến bị reset

  accAngle = atan2(ACC_SIGN * (float)v[0], (float)v[2]) * 57.2958f;
  gyroRaw  = (float)v[5] / GYRO_LSB;
  return true;
}

// Lấy trung bình 300 mẫu; false nếu lỗi đọc hoặc cảm biến bị rung
bool sampleStill(float &accMean, float &gyroMean) {
  float accSum = 0, gyroSum = 0, gMin = 1000, gMax = -1000;
  for (int i = 0; i < 300; i++) {
    float a, g;
    if (!mpuRead(a, g)) return false;
    accSum += a;
    gyroSum += g;
    if (g < gMin) gMin = g;
    if (g > gMax) gMax = g;
    delay(3);
  }
  if (gMax - gMin > 3.0f) return false;
  accMean = accSum / 300;
  gyroMean = gyroSum / 300;
  return true;
}

// ---------------- EEPROM ----------------
void saveSettings() {
  Stored s = {EE_MAGIC, angleOffset, K1, K2, wheelSign};
  EEPROM.put(0, s);
}

void loadSettings() {
  Stored s;
  EEPROM.get(0, s);
  if (s.magic != EE_MAGIC || !isfinite(s.offset) || !isfinite(s.k1) || !isfinite(s.k2)) return;
  if (fabs(s.offset) > 20 || s.k1 < 0 || s.k1 > 300 || s.k2 < 0 || s.k2 > 50) return;
  if (s.sign != 1 && s.sign != -1) return;
  angleOffset = s.offset;
  K1 = s.k1;
  K2 = s.k2;
  wheelSign = s.sign;
  calibrated = true;
}

// ---------------- Lệnh Serial ----------------
void printValues() {
  Serial.print(F("K1=")); Serial.print(K1);
  Serial.print(F(" K2=")); Serial.print(K2);
  Serial.print(F(" SIGN=")); Serial.print(wheelSign);
  Serial.print(F(" OFS=")); Serial.print(angleOffset);
  Serial.print(F(" CAL=")); Serial.println(calibrated ? 1 : 0);
}

bool parseGain(const char *text, float maxValue, float &out) {
  char *end;
  float v = strtod(text, &end);
  if (end == text || *end != '\0' || !isfinite(v) || v < 0 || v > maxValue) return false;
  out = v;
  return true;
}

void disableControl() {
  enabled = false;
  vertical = false;
  motorStop();
}

void processCmd(char *cmd) {
  if (strcmp(cmd, "X") == 0) {
    disableControl();
    Serial.println(F("OFF"));
  } else if (strcmp(cmd, "GO") == 0) {
    if (!calibrated) { Serial.println(F("CAL first")); return; }
    enabled = true;
    vertical = false;
    Serial.println(F("ENABLED"));
  } else if (strncmp(cmd, "K1:", 3) == 0) {
    Serial.println(parseGain(cmd + 3, 300, K1) ? F("OK K1") : F("BAD K1"));
  } else if (strncmp(cmd, "K2:", 3) == 0) {
    Serial.println(parseGain(cmd + 3, 50, K2) ? F("OK K2") : F("BAD K2"));
  } else if (enabled) {
    Serial.println(F("Type X first"));   // các lệnh dưới chỉ dùng khi đã tắt
  } else if (strcmp(cmd, "CAL") == 0) {
    Serial.println(F("Calibrating, hold still..."));
    float acc, gyro;
    if (sampleStill(acc, gyro) && fabs(acc) <= 20) {
      angleOffset = acc;
      gyroBias = gyro;
      filtAngle = acc;
      calibrated = true;
      saveSettings();
      Serial.print(F("CAL OK, offset="));
      Serial.println(angleOffset);
    } else {
      Serial.println(F("CAL FAILED"));
    }
    lastLoopUs = micros();
  } else if (strcmp(cmd, "SIGN") == 0) {
    wheelSign = -wheelSign;
    printValues();
  } else if (strcmp(cmd, "SAVE") == 0) {
    if (!calibrated) { Serial.println(F("CAL first")); return; }
    saveSettings();
    Serial.println(F("SAVED"));
    lastLoopUs = micros();
  } else if (strcmp(cmd, "P") == 0) {
    printValues();
  } else {
    Serial.println(F("UNKNOWN"));
  }
}

void readSerial() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      rxBuf[rxLen] = '\0';
      rxLen = 0;
      if (rxBuf[0] != '\0') processCmd(rxBuf);
    } else if (rxLen < sizeof(rxBuf) - 1) {
      rxBuf[rxLen++] = c;
    }
  }
}

// ---------------- Chương trình chính ----------------
void setup() {
  // Đưa motor về trạng thái dừng trước tiên
  pinMode(NIDEC_BRAKE, OUTPUT);
  digitalWrite(NIDEC_BRAKE, LOW);
  pinMode(NIDEC_DIR, OUTPUT);
  pinMode(NIDEC_PWM, OUTPUT);

  // Timer2: fast PWM khoảng 7.8kHz trên D3, như bài test motor
  TCCR2A = _BV(WGM21) | _BV(WGM20);
  TCCR2B = _BV(CS21);
  motorStop();

  pinMode(REAR_ENA, OUTPUT);
  pinMode(REAR_IN1, OUTPUT);
  pinMode(REAR_IN2, OUTPUT);
  digitalWrite(REAR_ENA, LOW);
  digitalWrite(REAR_IN1, LOW);
  digitalWrite(REAR_IN2, LOW);

  steering.attach(SERVO_PIN);
  steering.writeMicroseconds(1500);

  Serial.begin(9600);
  Wire.begin();
  Wire.setClock(100000UL);
#if defined(WIRE_HAS_TIMEOUT)
  Wire.setWireTimeout(3000, true);
#endif

  while (!mpuInit()) {
    Serial.println(F("MPU ERROR"));
    delay(1000);
  }

  loadSettings();

  Serial.println(F("Measuring gyro bias, hold still..."));
  float acc, gyro;
  while (!sampleStill(acc, gyro)) {
    Serial.println(F("Sensor moving or read error, retry..."));
    delay(500);
  }
  gyroBias = gyro;
  filtAngle = acc;

  printValues();
  Serial.println(F("READY: CAL | GO | X | K1: | K2: | SIGN | SAVE | P"));
  lastLoopUs = micros();
}

void loop() {
  readSerial();

  uint32_t nowUs = micros();
  if (nowUs - lastLoopUs < LOOP_US) return;
  float dt = (nowUs - lastLoopUs) * 1e-6f;
  lastLoopUs = nowUs;

  float accAngle, gyroRaw;
  if (!mpuRead(accAngle, gyroRaw)) {
    if (enabled) {
      disableControl();
      Serial.println(F("MPU READ ERROR -> OFF"));
    }
    return;
  }

  float gyroRate = gyroRaw - gyroBias;
  if (dt > 0.05f) {
    // Vòng lặp bị trễ: lấy lại góc từ gia tốc kế
    filtAngle = accAngle;
    if (enabled) {
      disableControl();
      Serial.println(F("LOOP DELAY -> OFF"));
    }
  } else {
    filtAngle = GYRO_AMOUNT * (filtAngle + gyroRate * dt) + (1.0f - GYRO_AMOUNT) * accAngle;
  }
  robotAngle = filtAngle - angleOffset;
  gyroFilt = GYRO_LPF * gyroRate + (1.0f - GYRO_LPF) * gyroFilt;

  if (fabs(robotAngle) > CUTOFF_DEG) vertical = false;
  else if (enabled && fabs(robotAngle) < ENGAGE_DEG) vertical = true;

  if (enabled && vertical) {
    int pwm = (int)constrain(K1 * robotAngle + K2 * gyroFilt, -(float)PWM_MAX, (float)PWM_MAX);
    motorCmd = -pwm * wheelSign;
    digitalWrite(NIDEC_BRAKE, HIGH);
    Motor1_control(motorCmd);
  } else {
    motorStop();
  }

  uint32_t nowMs = millis();
  if (nowMs - lastPrintMs >= PRINT_MS && Serial.availableForWrite() >= 48) {
    lastPrintMs = nowMs;
    Serial.print(F("A:")); Serial.print(robotAngle);
    Serial.print(F(" G:")); Serial.print(gyroFilt, 1);
    Serial.print(F(" M:")); Serial.print(motorCmd);
    Serial.println(!enabled ? F(" OFF") : (vertical ? F(" RUN") : F(" WAIT")));
  }
}
