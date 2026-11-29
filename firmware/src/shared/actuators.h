// =============================================================================
// actuators.h — Module M6: Actuator & Power Drive Module
// Điều khiển: Nidec 24H055M020 (bánh đà PWM), L298N (bánh sau), Servo (lái)
// =============================================================================
#pragma once
#include <Arduino.h>

// Khởi tạo tất cả các chân điều khiển cơ cấu chấp hành
// Phải gọi trong setup() TRƯỚC khi cấp nguồn motor
void actuators_init();

// Cập nhật tác vụ không chặn cho cơ cấu chấp hành (giảm tốc dần bánh đà)
// Gọi mỗi chu kỳ loop() với millis()
void actuators_tick(uint32_t nowMs);

// --- Nidec 24H055M020 (Bánh đà / Reaction Wheel — PWM trên D3) ---
// Ánh xạ tín hiệu điều khiển bánh đà có dấu [-NIDEC_PWM_MAX_OUT, +NIDEC_PWM_MAX_OUT]
// sang DIR (D4), BRAKE (D5) và xung PWM trên D3 có kẹp biên an toàn.
void nidec_setWheelCmd(int16_t wheelCmd);

// Giảm tốc dần PWM về 0 rồi đóng phanh (không chặn, dùng khi Fail-Safe / mất kết nối)
void nidec_smoothBrake();

// Hãm phanh điện từ tức thì (chỉ dùng khi khởi tạo hoặc dừng tĩnh)
void nidec_brakeImmediate();

// Lấy giá trị PWM có dấu hiện tại của bánh đà (gửi lên telemetry)
int16_t nidec_getSignedPwm();

// --- L298N (Bánh sau / Drive Wheel) ---
// speed: [-L298N_MAX_DUTY, +L298N_MAX_DUTY], 0 = dừng
void l298n_setSpeed(int16_t speed);

// --- Servo (Bánh trước / Steering) ---
// angle: góc tuyệt đối [SERVO_MIN_DEG, SERVO_MAX_DEG]
void servo_setAngle(uint8_t angle);

// Trả về vị trí trung tâm
void servo_center();

// Dừng toàn bộ cơ cấu chấp hành theo chế độ giảm tốc mượt không chặn (Fail-Safe)
void actuators_smoothStopAll();

// Dừng tức thì toàn bộ cơ cấu chấp hành (chỉ dùng trong setup / trước khi CAL)
void actuators_stopAll();
