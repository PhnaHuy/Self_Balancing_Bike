// imu.h — MPU6050 (đọc thanh ghi trực tiếp để phát hiện lỗi I2C) + Complementary Filter
#pragma once
#include <Arduino.h>

struct ImuData {
    float angleDeg;   // Góc đã lọc, CHƯA trừ offset
    float gyroDps;    // Tốc độ góc đã trừ bias
};

bool imu_init();                          // false nếu không giao tiếp được
bool imu_update(float dt_s, ImuData& out); // false nếu đọc lỗi
void imu_resetFilter();
void imu_setGyroBias(float biasDps);
// Hiệu chuẩn (chặn khoảng 1s, chỉ gọi khi bánh đà đang dừng).
// false nếu lỗi I2C hoặc cảm biến bị rung/di chuyển.
bool imu_calibrate(float& offsetDeg, float& gyroBiasDps);
