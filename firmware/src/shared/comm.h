// comm.h — Nhận lệnh theo dòng (không chặn) và gửi telemetry
#pragma once
#include <Arduino.h>

void  comm_init();
char* comm_readLine();   // nullptr nếu chưa đủ một dòng
// Chỉ gửi khi bộ đệm TX đủ chỗ, để không làm trễ vòng điều khiển
void  comm_sendTelemetry(float angleDeg, float gyroDps, int16_t wheelPwm);
// Đọc đúng n số thực ngăn cách bằng dấu phẩy
bool  comm_parseFloats(const char* text, float* out, uint8_t n);
