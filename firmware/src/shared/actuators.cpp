// =============================================================================
// actuators.cpp — Module M6: Actuator & Power Drive Module
// =============================================================================
#include "actuators.h"
#include "config.h"
#include "nidec_pwm.h"
#include <Servo.h>

static Servo g_servo;

void actuators_init() {
    // --- Nidec 24H055M020 (PWM trên D3, DIR D4, BRAKE D5) ---
    nidec_pwm_init();

    // --- L298N bánh sau (ENA D6, IN1 D7, IN2 D8) ---
    pinMode(PIN_L298N_ENA, OUTPUT);
    pinMode(PIN_L298N_IN1, OUTPUT);
    pinMode(PIN_L298N_IN2, OUTPUT);
    l298n_setSpeed(0);

    // --- Servo lái (D9, nguồn 5V riêng qua L7805, nối chung GND) ---
    g_servo.attach(PIN_SERVO);
    servo_center();
}

void actuators_tick(uint32_t nowMs) {
    nidec_updateDecel(nowMs);
}

void nidec_smoothBrake() {
    nidec_smoothStopAndBrake();
}

void nidec_brakeImmediate() {
    nidec_applyImmediatePwm(0);
    nidec_requestBrake(true);
}

// =============================================================================
// L298N — Bánh sau
// ENA = PWM tốc độ trên Timer0 (D6), IN1/IN2 = chiều quay
// =============================================================================
void l298n_setSpeed(int16_t speed) {
    speed = (int16_t)constrain(speed, -L298N_MAX_DUTY, L298N_MAX_DUTY);

    if (speed == 0) {
        analogWrite(PIN_L298N_ENA, 0);
        digitalWrite(PIN_L298N_IN1, LOW);
        digitalWrite(PIN_L298N_IN2, LOW);
    } else if (speed > 0) {
        digitalWrite(PIN_L298N_IN1, HIGH);
        digitalWrite(PIN_L298N_IN2, LOW);
        analogWrite(PIN_L298N_ENA, (uint8_t)speed);
    } else {
        digitalWrite(PIN_L298N_IN1, LOW);
        digitalWrite(PIN_L298N_IN2, HIGH);
        analogWrite(PIN_L298N_ENA, (uint8_t)(-speed));
    }
}

// =============================================================================
// Servo — Bánh trước (Lái)
// =============================================================================
void servo_setAngle(uint8_t angle) {
    uint8_t safeAngle = (uint8_t)constrain(angle, SERVO_MIN_DEG, SERVO_MAX_DEG);
    g_servo.write(safeAngle);
}

void servo_center() {
    servo_setAngle(SERVO_CENTER_DEG);
}

// =============================================================================
// Dừng an toàn không chặn (giảm tốc dần bánh đà để tránh giật/lắc lư)
// =============================================================================
void actuators_smoothStopAll() {
    nidec_smoothBrake();
    l298n_setSpeed(0);
    servo_center();
}

void actuators_stopAll() {
    nidec_brakeImmediate();
    l298n_setSpeed(0);
    servo_center();
}
