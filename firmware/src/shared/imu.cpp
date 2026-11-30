#include "imu.h"
#include "config.h"
#include <Wire.h>

#define REG_CONFIG        0x1A
#define REG_GYRO_CONFIG   0x1B
#define REG_ACCEL_CONFIG  0x1C
#define REG_ACCEL_XOUT_H  0x3B
#define REG_PWR_MGMT_1    0x6B
#define GYRO_LSB_PER_DPS  131.0f   // thang ±250°/s

static float g_angle    = 0.0f;
static float g_gyroFilt = 0.0f;
static float g_bias     = 0.0f;
static bool  g_filterReady = false;

static bool writeReg(uint8_t reg, uint8_t val) {
    Wire.beginTransmission(MPU6050_I2C_ADDR);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

// Trả về góc gia tốc (°) và tốc độ góc thô (°/s, chưa trừ bias)
static bool readSample(float& accAngle, float& gyroRaw) {
    Wire.beginTransmission(MPU6050_I2C_ADDR);
    Wire.write(REG_ACCEL_XOUT_H);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((uint8_t)MPU6050_I2C_ADDR, (uint8_t)14) != 14) return false;

    int16_t v[7];  // ax, ay, az, temp, gx, gy, gz
    for (uint8_t i = 0; i < 7; i++) {
        uint8_t hi = Wire.read();
        uint8_t lo = Wire.read();
        v[i] = (int16_t)(((uint16_t)hi << 8) | lo);
    }
    // Cả 3 trục gia tốc bằng 0: cảm biến bị reset (đang sleep) hoặc dữ liệu hỏng
    if (v[0] == 0 && v[1] == 0 && v[2] == 0) return false;

    float ax = (float)v[0];
    if (IMU_FLIP_AX) ax = -ax;   // ép sang float trước nên -32768 không bị tràn
    accAngle = atan2f(ax, (float)v[2]) * (float)RAD_TO_DEG;
    gyroRaw  = (float)v[5] / GYRO_LSB_PER_DPS;
    return true;
}

bool imu_init() {
    Wire.begin();
    delay(100);
    Wire.setClock(100000UL);
#if defined(WIRE_HAS_TIMEOUT)
    Wire.setWireTimeout(3000, true);   // Không để bus I2C treo vòng điều khiển
#endif
    bool ok = writeReg(REG_PWR_MGMT_1, 0x01);       // đánh thức, clock theo gyro X
    delay(50);
    ok = ok && writeReg(REG_CONFIG, 0x03);          // DLPF khoảng 42Hz
    ok = ok && writeReg(REG_GYRO_CONFIG, 0x00);     // ±250°/s
    ok = ok && writeReg(REG_ACCEL_CONFIG, 0x00);    // ±2g
    delay(50);
    g_filterReady = false;
    return ok;
}

bool imu_update(float dt_s, ImuData& out) {
    float acc, gyro;
    if (!readSample(acc, gyro)) return false;
    gyro -= g_bias;
    if (!g_filterReady) {
        g_angle    = acc;
        g_gyroFilt = gyro;
        g_filterReady = true;
    } else {
        float a = COMP_FILTER_TIME_CONSTANT_S / (COMP_FILTER_TIME_CONSTANT_S + dt_s);
        g_angle    = a * (g_angle + gyro * dt_s) + (1.0f - a) * acc;
        g_gyroFilt = COMP_FILTER_GYRO_LPF * gyro + (1.0f - COMP_FILTER_GYRO_LPF) * g_gyroFilt;
    }
    out.angleDeg = g_angle;
    out.gyroDps  = g_gyroFilt;
    return true;
}

void imu_resetFilter()           { g_filterReady = false; }
void imu_setGyroBias(float bias) { g_bias = bias; }

bool imu_calibrate(float& offsetDeg, float& gyroBiasDps) {
    float accSum = 0, gyroSum = 0, gMin = 1000, gMax = -1000;
    for (uint16_t i = 0; i < CAL_SAMPLES; i++) {
        float acc, gyro;
        if (!readSample(acc, gyro)) return false;
        accSum  += acc;
        gyroSum += gyro;
        if (gyro < gMin) gMin = gyro;
        if (gyro > gMax) gMax = gyro;
        delay(5);
    }
    if ((gMax - gMin) > CAL_MAX_GYRO_SPAN_DPS) return false;
    float offset = accSum / CAL_SAMPLES;
    if (fabs(offset) > CAL_MAX_OFFSET_DEG) return false;

    offsetDeg   = offset;
    gyroBiasDps = gyroSum / CAL_SAMPLES;
    g_bias      = gyroBiasDps;
    g_angle     = offset;
    g_filterReady = true;
    return true;
}
