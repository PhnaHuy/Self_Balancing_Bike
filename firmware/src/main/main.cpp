// =============================================================================
// main.cpp — Chương trình chính cân bằng & điều khiển xe (Arduino Uno R3)
// Đồng bộ phần cứng theo balance_wheel.cpp + đầy đủ điều khiển Bluetooth (M1–M7):
//   - Nidec 24H: D3 (7.8kHz PWM đảo), D4 (DIR), D5 (BRAKE: HIGH=chạy, LOW=phanh)
//   - MPU6050  : I2C trực tiếp 100kHz, ACC_SIGN=-1, GYRO_AMOUNT=0.996, GYRO_LPF=0.4
//   - L298N    : D6 (ENA), D7 (IN1), D8 (IN2) qua lệnh M:<speed>,<angle>\n
//   - Servo    : D9 qua lệnh M:<speed>,<angle>\n
//
// Lệnh Serial / HC-05 (9600 baud, kết thúc '\n'):
//   START / GO     bật chế độ chờ cân bằng (tự chạy khi |góc| < 0.4°)
//   STOP / X       tắt điều khiển, dừng mềm & phanh bánh đà, dừng bánh sau
//   M:spd,ang      điều khiển bánh sau [-255..255] & lái Servo [45..135]
//   P:k1,k2[,k3]   cập nhật K1 (góc), K2 (vận tốc góc), K3 (tích phân)
//   K1:<v> / K2:<v> chỉnh riêng K1 hoặc K2
//   T:<kt>         hệ số tự bù điểm cân bằng (0 = tắt)
//   CAL            hiệu chuẩn điểm cân bằng & gyro bias (tự lưu EEPROM)
//   SAVE           lưu thông số hiện tại vào EEPROM
//   SIGN           đảo chiều đáp ứng bánh đà (±1)
//   WTEST          (trên giá đỡ) test quay bánh đà 1.5s
//   RATE:<ms>      chu kỳ telemetry 50..2000ms (0 = tắt)
//   STATUS         in toàn bộ thông số hiện tại
// =============================================================================
#include <Arduino.h>
#include "../shared/config.h"
#include "../shared/imu.h"
#include "../shared/pid.h"
#include "../shared/actuators.h"
#include "../shared/comm.h"
#include "../shared/eeprom_store.h"

enum State : uint8_t { ST_IDLE, ST_ARMING, ST_BALANCING, ST_WTEST };

static State    g_state = ST_IDLE;
static Settings g_set;
static ImuData  g_imu = {0.0f, 0.0f};
static bool     g_imuValid = false;
static uint32_t g_lastLoopUs = 0;
static uint32_t g_lastTelemMs = 0;
static uint32_t g_telemPeriodMs = TELEMETRY_INTERVAL_MS;
static uint32_t g_armSinceMs = 0;
static uint32_t g_satSinceMs = 0;
static uint32_t g_wtestStartMs = 0;

// Điều khiển di chuyển bánh sau & lái
static int16_t  g_moveSpeed     = 0;
static uint32_t g_lastMoveCmdMs = 0;

static float tiltDeg() { return g_imu.angleDeg - g_set.angleOffset; }

static void stopAll(const __FlashStringHelper* msg) {
    if (g_state == ST_BALANCING || g_state == ST_WTEST) actuators_stopWheel();
    g_state = ST_IDLE;
    g_moveSpeed = 0;
    actuators_setDrive(0);
    actuators_setSteer(SERVO_CENTER_DEG);
    Serial.println(msg);
}

static void controlStep(float dt_s, uint32_t nowMs) {
    switch (g_state) {
    case ST_ARMING: {
        bool ready = fabs(tiltDeg()) < ARM_ANGLE_DEG && fabs(g_imu.gyroDps) < ARM_GYRO_DPS
                     && actuators_isWheelStopped();
        if (!ready) {
            g_armSinceMs = nowMs;
        } else if (nowMs - g_armSinceMs >= ARM_HOLD_MS) {
            balance_reset();
            g_satSinceMs = nowMs;
            g_state = ST_BALANCING;
            Serial.println(F("OK:BALANCING"));
        }
        break;
    }
    case ST_BALANCING: {
        if (fabs(tiltDeg()) > TILT_FAILSAFE_DEG) {
            stopAll(F("WARN:TILT"));
            return;
        }
        float wheel = balance_update(g_set.gains, tiltDeg(), g_imu.gyroDps, dt_s);
        if (fabs(wheel) < NIDEC_PWM_MAX_OUT - 1) {
            g_satSinceMs = nowMs;
        } else if (nowMs - g_satSinceMs >= SATURATION_LIMIT_MS) {
            stopAll(F("WARN:SATURATED"));
            return;
        }
        actuators_setWheel(wheel, g_set.wheelSign);
        actuators_setDrive(g_moveSpeed);
        break;
    }
    case ST_WTEST: {
        uint32_t t = nowMs - g_wtestStartMs;
        if (t >= 1500UL) {
            stopAll(F("OK:WTEST_DONE"));
            return;
        }
        float wheel = (t < 500UL) ? (float)WTEST_PWM * t / 500.0f : (float)WTEST_PWM;
        actuators_setWheel(wheel, g_set.wheelSign);
        break;
    }
    default:
        break;
    }
}

static void printStatus() {
    Serial.print(F("OK:K="));
    Serial.print(g_set.gains.k1, 2); Serial.print(',');
    Serial.print(g_set.gains.k2, 2); Serial.print(',');
    Serial.print(g_set.gains.k3, 2);
    Serial.print(F(" KT="));   Serial.print(g_set.gains.kt, 4);
    Serial.print(F(" OFS="));  Serial.print(g_set.angleOffset, 2);
    Serial.print(F(" BIAS=")); Serial.print(g_set.gyroBias, 2);
    Serial.print(F(" SIGN=")); Serial.print(g_set.wheelSign);
    Serial.print(F(" CAL="));  Serial.print(g_set.calibrated ? 1 : 0);
    Serial.print(F(" TRIM=")); Serial.println(balance_getTrim(), 2);
}

static bool requireIdle() {
    if (g_state == ST_IDLE && actuators_isWheelStopped()) return true;
    Serial.println(F("ERROR:STOP_FIRST"));
    return false;
}

static void handleMoveCommand(char* payload, uint32_t nowMs) {
    char* comma = strchr(payload, ',');
    if (comma == nullptr) return;
    *comma = '\0';

    int16_t spd   = (int16_t)constrain(atoi(payload), MOVE_SPEED_MIN, MOVE_SPEED_MAX);
    uint8_t angle = (uint8_t)constrain(atoi(comma + 1), SERVO_MIN_DEG, SERVO_MAX_DEG);

    g_moveSpeed = (g_state == ST_BALANCING) ? spd : 0;
    g_lastMoveCmdMs = nowMs;

    actuators_setSteer(angle);
    if (g_state == ST_BALANCING) {
        actuators_setDrive(g_moveSpeed);
    }
}

static void processCmd(char* cmd, uint32_t nowMs) {
    if (strncmp(cmd, "M:", 2) == 0) {
        handleMoveCommand(cmd + 2, nowMs);
        return;
    }

    if (strcmp(cmd, "STOP") == 0 || strcmp(cmd, "X") == 0) {
        stopAll(F("OK:STOP"));
    } else if (strcmp(cmd, "START") == 0 || strcmp(cmd, "GO") == 0) {
        if (!requireIdle()) return;
        if (!g_set.calibrated) { Serial.println(F("ERROR:CAL_FIRST")); return; }
        if (!g_imuValid)       { Serial.println(F("ERROR:IMU")); return; }
        g_state = ST_ARMING;
        g_armSinceMs = nowMs;
        Serial.println(F("OK:ARMING"));
    } else if (strcmp(cmd, "CAL") == 0) {
        if (!requireIdle()) return;
        Serial.println(F("OK:CAL_HOLD_STILL"));
        float offset, bias;
        if (imu_calibrate(offset, bias)) {
            g_set.angleOffset = offset;
            g_set.gyroBias = bias;
            g_set.calibrated = true;
            balance_reset();
            eeprom_save(g_set);
            Serial.print(F("OK:CAL_DONE "));
            Serial.println(offset, 2);
        } else {
            Serial.println(F("ERROR:CAL_FAILED"));
        }
        g_lastLoopUs = micros();
    } else if (strcmp(cmd, "SAVE") == 0) {
        if (!requireIdle()) return;
        eeprom_save(g_set);
        Serial.println(F("OK:SAVED"));
        g_lastLoopUs = micros();
    } else if (strcmp(cmd, "WTEST") == 0) {
        if (!requireIdle()) return;
        if (!g_imuValid) { Serial.println(F("ERROR:IMU")); return; }
        g_state = ST_WTEST;
        g_wtestStartMs = nowMs;
        Serial.println(F("OK:WTEST"));
    } else if (strcmp(cmd, "SIGN") == 0) {
        if (!requireIdle()) return;
        g_set.wheelSign = -g_set.wheelSign;
        Serial.print(F("OK:SIGN="));
        Serial.println(g_set.wheelSign);
    } else if (strcmp(cmd, "STATUS") == 0 || strcmp(cmd, "P") == 0) {
        if (requireIdle()) printStatus();
    } else if (strncmp(cmd, "K1:", 3) == 0) {
        float k1;
        if (comm_parseFloats(cmd + 3, &k1, 1) && k1 >= 0 && k1 <= BAL_K1_MAX) {
            g_set.gains.k1 = k1;
            Serial.println(F("OK:K1"));
        } else {
            Serial.println(F("ERROR:BAD_K1"));
        }
    } else if (strncmp(cmd, "K2:", 3) == 0) {
        float k2;
        if (comm_parseFloats(cmd + 3, &k2, 1) && k2 >= 0 && k2 <= BAL_K2_MAX) {
            g_set.gains.k2 = k2;
            Serial.println(F("OK:K2"));
        } else {
            Serial.println(F("ERROR:BAD_K2"));
        }
    } else if (strncmp(cmd, "P:", 2) == 0) {
        float k[3];
        if (comm_parseFloats(cmd + 2, k, 3) &&
            k[0] >= 0 && k[0] <= BAL_K1_MAX && k[1] >= 0 && k[1] <= BAL_K2_MAX &&
            k[2] >= 0 && k[2] <= BAL_K3_MAX) {
            g_set.gains.k1 = k[0];
            g_set.gains.k2 = k[1];
            g_set.gains.k3 = k[2];
            Serial.println(F("OK:P"));
        } else {
            Serial.println(F("ERROR:BAD_P"));
        }
    } else if (strncmp(cmd, "T:", 2) == 0) {
        float kt;
        if (comm_parseFloats(cmd + 2, &kt, 1) && kt >= 0 && kt <= BAL_KT_MAX) {
            g_set.gains.kt = kt;
            Serial.println(F("OK:T"));
        } else {
            Serial.println(F("ERROR:BAD_T"));
        }
    } else if (strncmp(cmd, "RATE:", 5) == 0) {
        float ms;
        if (comm_parseFloats(cmd + 5, &ms, 1) && (ms == 0 || (ms >= 50 && ms <= 2000))) {
            g_telemPeriodMs = (uint32_t)ms;
            Serial.println(F("OK:RATE"));
        } else {
            Serial.println(F("ERROR:BAD_RATE"));
        }
    } else {
        Serial.println(F("ERROR:UNKNOWN"));
    }
}

void setup() {
    actuators_init();   // đưa motor về trạng thái an toàn trước tiên
    comm_init();

    eeprom_defaults(g_set);
    if (!eeprom_load(g_set)) Serial.println(F("WARN:EEPROM_DEFAULT"));

    while (!imu_init()) {
        Serial.println(F("ERROR:IMU_INIT"));
        delay(1000);
    }
    imu_setGyroBias(g_set.gyroBias);

    Serial.println(F("OK:READY"));
    g_lastLoopUs = micros();
    g_lastMoveCmdMs = millis();
}

void loop() {
    uint32_t nowMs = millis();

    char* line = comm_readLine();
    if (line != nullptr) processCmd(line, nowMs);

    actuators_update(nowMs);

    // Watchdog mất tín hiệu điều khiển di chuyển M: (>500ms -> dừng bánh sau, trả lái)
    if (g_moveSpeed != 0 && (nowMs - g_lastMoveCmdMs) > CMD_WATCHDOG_MS) {
        g_moveSpeed = 0;
        actuators_setDrive(0);
        actuators_setSteer(SERVO_CENTER_DEG);
    }

    uint32_t nowUs = micros();
    uint32_t elapsedUs = nowUs - g_lastLoopUs;
    if (elapsedUs >= PID_LOOP_INTERVAL_US) {
        g_lastLoopUs = nowUs;

        if (elapsedUs > LOOP_OVERRUN_US) {
            imu_resetFilter();
            if (g_state == ST_BALANCING) stopAll(F("WARN:LOOP_OVERRUN"));
        }

        g_imuValid = imu_update(elapsedUs * 1e-6f, g_imu);
        if (g_imuValid) {
            controlStep(elapsedUs * 1e-6f, nowMs);
        } else {
            imu_resetFilter();
            if (g_state != ST_IDLE) stopAll(F("WARN:IMU_FAIL"));
        }
    }

    if (g_telemPeriodMs != 0 && g_imuValid && nowMs - g_lastTelemMs >= g_telemPeriodMs) {
        g_lastTelemMs = nowMs;
        comm_sendTelemetry(tiltDeg(), g_imu.gyroDps, actuators_getWheelPwm());
    }
}
