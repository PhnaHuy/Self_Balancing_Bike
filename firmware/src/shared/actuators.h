// actuators.h — Bánh đà (qua nidec_pwm), bánh sau (L298N) và lái (Servo)
#pragma once
#include <Arduino.h>

void    actuators_init();
void    actuators_setWheel(float wheel, int8_t sign);  // wheel: lệnh có dấu
void    actuators_stopWheel();                         // giảm tốc mượt, không điều khiển BRAKE
void    actuators_update(uint32_t nowMs);              // gọi liên tục trong loop()
bool    actuators_isWheelStopped();
int16_t actuators_getWheelPwm();                       // PWM đang xuất, dấu theo lệnh

void    actuators_setDrive(int16_t speed);             // L298N bánh sau [-180..+180]
void    actuators_setSteer(uint8_t angleDeg);          // Servo lái [45..135]
