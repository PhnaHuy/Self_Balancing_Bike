#include "actuators.h"
#include "config.h"
#include "nidec_pwm.h"
#include <Servo.h>

static Servo   g_servo;
static uint8_t g_lastSteerAngle = SERVO_CENTER_DEG;
static int16_t g_lastWheelCmd   = 0;

void actuators_init() {
    nidec_pwm_init();   // Timer2 7.8kHz, PWM đảo = 255 (0% lực), BRAKE = LOW (phanh)

    pinMode(PIN_L298N_ENA, OUTPUT);
    pinMode(PIN_L298N_IN1, OUTPUT);
    pinMode(PIN_L298N_IN2, OUTPUT);
    actuators_setDrive(0);

    g_servo.attach(PIN_SERVO);
    g_lastSteerAngle = SERVO_CENTER_DEG;
    g_servo.write(g_lastSteerAngle);
}

void actuators_setWheel(float wheel, int8_t sign) {
    int16_t cmd = (int16_t)constrain((int)(wheel * sign), -NIDEC_PWM_MAX_OUT, NIDEC_PWM_MAX_OUT);
    g_lastWheelCmd = cmd;
    nidec_setWheelCmd(cmd);
}

void actuators_stopWheel() {
    g_lastWheelCmd = 0;
    nidec_smoothStopAndBrake();
}

void actuators_update(uint32_t nowMs)     { nidec_updateDecel(nowMs); }
bool actuators_isWheelStopped()           { return !nidec_isDecelActive() && nidec_getCurrentPwm() == 0; }
int16_t actuators_getWheelPwm()           { return actuators_isWheelStopped() ? 0 : g_lastWheelCmd; }

void actuators_setDrive(int16_t speed) {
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

void actuators_setSteer(uint8_t angleDeg) {
    uint8_t safe = (uint8_t)constrain(angleDeg, SERVO_MIN_DEG, SERVO_MAX_DEG);
    if (safe == g_lastSteerAngle) return;
    g_lastSteerAngle = safe;
    g_servo.write(safe);
}
