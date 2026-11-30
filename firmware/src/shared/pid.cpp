#include "pid.h"
#include "config.h"

static float g_integral = 0.0f;  // tích phân sai số góc (anti-windup)
static float g_trim     = 0.0f;  // độ lệch điểm cân bằng ước lượng (°)

void balance_reset() {
    g_integral = 0.0f;
    g_trim     = 0.0f;
}

float balance_update(const BalanceGains& g, float angleDeg, float gyroDps, float dt_s) {
    float err = angleDeg - g_trim;
    g_integral = constrain(g_integral + err * dt_s, -BAL_INTEGRAL_CLAMP, BAL_INTEGRAL_CLAMP);

    // Khớp 100% công thức balance_wheel.cpp: K1*angle + K2*gyro (+ tùy chọn K3*integral)
    float pwm = g.k1 * err + g.k2 * gyroDps + g.k3 * g_integral;
    pwm = constrain(pwm, -(float)NIDEC_PWM_MAX_OUT, (float)NIDEC_PWM_MAX_OUT);

    // Nếu bánh đà phải bù lệch về một phía lâu dài, dịch dần điểm cân bằng (khi kt > 0)
    if (g.kt > 0.0f) {
        g_trim = constrain(g_trim - g.kt * pwm * dt_s,
                           -BAL_TRIM_LIMIT_DEG, BAL_TRIM_LIMIT_DEG);
    }
    return -pwm;  // Dấu âm khớp motorCmd = -pwm * wheelSign trong balance_wheel.cpp
}

float balance_getTrim() { return g_trim; }
