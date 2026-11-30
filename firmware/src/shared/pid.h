// pid.h — Bộ điều khiển cân bằng bánh đà (giữ tên file theo cấu trúc README)
#pragma once
#include <Arduino.h>

struct BalanceGains {
    float k1;  // theo góc
    float k2;  // theo tốc độ góc
    float k3;  // theo mức bánh đà (kéo bánh đà khỏi bão hòa)
    float kt;  // tự bù điểm cân bằng
};

void  balance_reset();
// angleDeg: góc đã trừ offset. Trả về lệnh bánh đà [-NIDEC_PWM_MAX_OUT, +NIDEC_PWM_MAX_OUT]
float balance_update(const BalanceGains& g, float angleDeg, float gyroDps, float dt_s);
float balance_getTrim();
