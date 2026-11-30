// =============================================================================
// config.h — Hằng số cấu hình chung cho toàn bộ firmware
// Đồng bộ theo cấu hình phần cứng đã xác nhận từ balance_wheel.cpp
// =============================================================================
#pragma once

// --- Chân GPIO / Pin Mapping (Arduino Uno R3) ---
// Giao tiếp I2C (phần cứng cố định): SDA = A4, SCL = A5

// Nidec 24H055M020 — Bánh đà (Reaction Wheel)
// Timer2 Fast PWM ~7.8kHz trên D3, PWM đảo (255 - duty),
// BRAKE tích cực mức THẤP (HIGH = chạy, LOW = phanh/dừng).
#define PIN_NIDEC_PWM       3   // Xung PWM điều tốc (Timer2 OC2B)
#define PIN_NIDEC_DIR       4   // Chiều quay
#define PIN_NIDEC_BRAKE     5   // HIGH = chạy, LOW = phanh/dừng

// L298N — Bánh sau (Drive Wheel, Motor giảm tốc)
#define PIN_L298N_ENA       6   // PWM tốc độ bánh sau (Timer0 OC0A)
#define PIN_L298N_IN1       7   // Chiều quay H-Bridge In1
#define PIN_L298N_IN2       8   // Chiều quay H-Bridge In2

// Servo — Bánh trước (Steering)
// Nguồn 5V riêng qua L7805, nối chung GND với toàn hệ thống
#define PIN_SERVO           9   // Servo PWM (Timer1 OC1A)

// HC-05 Bluetooth — Cổng Serial phần cứng D0 (RX) / D1 (TX)
#define HC05_BAUD_RATE      9600

// --- MPU6050 I2C ---
#define MPU6050_I2C_ADDR    0x68
#define IMU_FLIP_AX         true     // đã xác nhận bằng test_mpu6050 (FLIP = ON, ACC_SIGN = -1)

// --- Bộ lọc Complementary Filter & Calib (theo balance_wheel.cpp) ---
// tau = 2.49s -> tại dt = 10ms, alpha = 2.49 / 2.50 = 0.996 (khớp GYRO_AMOUNT = 0.996)
#define COMP_FILTER_TIME_CONSTANT_S 2.49f
#define COMP_FILTER_GYRO_LPF        0.4f
#define CAL_SAMPLES                 300
#define CAL_MAX_GYRO_SPAN_DPS       3.0f
#define CAL_MAX_OFFSET_DEG          20.0f

// --- Chu kỳ vòng lặp ---
#define PID_LOOP_INTERVAL_US    10000UL  // 10ms = 100Hz
#define LOOP_OVERRUN_US         50000UL  // > 50ms coi là trễ vòng lặp
#define TELEMETRY_INTERVAL_MS   50UL     // Gửi telemetry: 50ms = 20Hz
#define CMD_WATCHDOG_MS         500UL    // Ngưỡng mất kết nối lệnh di chuyển M:

// --- Thông số cân bằng mặc định (K1, K2, K3, Kt) ---
#define BAL_DEFAULT_K1      40.0f    // Hệ số góc (PWM / độ)
#define BAL_DEFAULT_K2       3.0f    // Hệ số tốc độ góc (PWM / (độ/s))
#define BAL_DEFAULT_K3       0.0f    // Hệ số tích phân (0 = PD thuần như tác giả)
#define BAL_DEFAULT_KT       0.0f    // Hệ số tự bù điểm cân bằng
#define WHEEL_DEFAULT_SIGN   1       // +1 hoặc -1 (đảo bằng lệnh SIGN)

#define BAL_K1_MAX          300.0f
#define BAL_K2_MAX           50.0f
#define BAL_K3_MAX           50.0f
#define BAL_KT_MAX            5.0f
#define BAL_INTEGRAL_CLAMP  100.0f
#define BAL_TRIM_LIMIT_DEG    5.0f

// --- Ngưỡng an toàn cân bằng (hysteresis theo balance_wheel.cpp) ---
#define ARM_ANGLE_DEG       0.4f     // Chỉ kích hoạt khi |góc| < 0.4°
#define ARM_GYRO_DPS       10.0f     // Tốc độ góc tối đa khi arming
#define ARM_HOLD_MS         200UL    // Giữ thẳng 200ms để bắt đầu
#define TILT_FAILSAFE_DEG  10.0f     // Ngắt khi |góc| > 10° (CUTOFF_DEG)
#define SATURATION_LIMIT_MS 1500UL   // Ngắt nếu bão hòa PWM liên tục > 1.5s
#define WTEST_PWM           80       // Mức PWM dùng cho lệnh WTEST

// --- Giới hạn PWM & Giảm tốc an toàn Nidec 24H055M020 ---
#define NIDEC_PWM_MAX_OUT        200
#define NIDEC_MIN_PWM            0
#define NIDEC_DECEL_STEP_PWM     5
#define NIDEC_DECEL_INTERVAL_MS  20UL
#define NIDEC_BRAKE_ON_LEVEL     LOW   // LOW = phanh/dừng, HIGH = chạy (theo balance_wheel.cpp)
#define NIDEC_DEFAULT_INVERT_PWM true  // PWM đảo: 255 - duty (theo balance_wheel.cpp)

// L298N bánh sau
#define L298N_MAX_DUTY      180      // Giới hạn duty cycle tối đa (~70%)

// --- Servo lái ---
#define SERVO_CENTER_DEG    90
#define SERVO_MIN_DEG       45
#define SERVO_MAX_DEG      135

// --- EEPROM ---
#define EEPROM_VALID_MAGIC  0x5D
#define EEPROM_ADDR_DATA    0

// --- Buffer lệnh Serial ---
#define CMD_BUFFER_SIZE     48

// --- Điều khiển di chuyển (lệnh M:) ---
#define MOVE_SPEED_MAX      255
#define MOVE_SPEED_MIN     -255
