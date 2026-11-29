// =============================================================================
// nidec_pwm.h — Driver dùng chung cho động cơ bánh đà Nidec 24H055M020
// Chế độ PWM (analogWrite) trên chân D3 (Timer2 OC2B), DIR (D4), BRAKE (D5)
// Hỗ trợ đảo xung INV (255 - duty) và giảm tốc dần không chặn (millis()).
// Dùng chung cho cả chương trình chính (main) và chương trình test (test_nidec).
// =============================================================================
#pragma once
#include <Arduino.h>

enum NidecModeType : uint8_t {
    NIDEC_MODE_STOP = 0,
    NIDEC_MODE_PWM  = 1
};

enum NidecPendingAction : uint8_t {
    NIDEC_PENDING_NONE = 0,
    NIDEC_PENDING_DIR,
    NIDEC_PENDING_BRAKE
};

// Khởi tạo chân D3/D4/D5 với trạng thái an toàn ban đầu (BRAKE=HIGH, PWM=0)
void nidec_pwm_init();

// Xuất độ rộng xung PWM ra chân D3 (áp dụng cờ đảo xung INV nếu đang bật)
void nidec_writePwmPin(uint8_t duty);

// Áp dụng ngay lập tức mức PWM (0..255), hủy trạng thái giảm tốc nếu có
void nidec_applyImmediatePwm(uint8_t duty);

// Bắt đầu giảm tốc dần PWM về 0 theo chu kỳ không chặn (millis())
// Sau khi về 0 sẽ tự thực thi hành động chờ (đổi DIR hoặc đóng/nhả BRAKE)
void nidec_startSmoothStop(NidecPendingAction nextAct = NIDEC_PENDING_NONE);

// Cập nhật từng bước giảm tốc (phải gọi định kỳ trong loop() bằng millis())
void nidec_updateDecel(uint32_t nowMs);

// Đảo chiều quay (nếu đang chạy sẽ giảm tốc về 0 trước rồi mới đổi DIR)
void nidec_requestDir(bool dirHigh);

// Đổi trạng thái phanh D5 (nếu đang chạy sẽ giảm tốc về 0 trước rồi mới đổi BRAKE)
void nidec_requestBrake(bool brakeHigh);

// Kích hoạt dừng mềm rồi đóng phanh (dùng cho Fail-Safe / mất kết nối)
void nidec_smoothStopAndBrake();

// Đảo cờ INV (255 - duty) và cập nhật ngay PWM hiện tại
bool nidec_toggleInvertPwm();

// Ánh xạ tín hiệu điều khiển cân bằng có dấu [-NIDEC_PWM_MAX_OUT, +NIDEC_PWM_MAX_OUT]
// sang DIR (D4), nhả BRAKE (D5) và độ rộng xung PWM trên D3 có kẹp biên an toàn.
void nidec_setWheelCmd(int16_t wheelCmd);

// Các hàm truy vấn trạng thái hiện tại
NidecModeType nidec_getMode();
bool          nidec_isDecelActive();
uint8_t       nidec_getCurrentPwm();
uint8_t       nidec_getTargetPwm();
int16_t       nidec_getSignedPwm();
bool          nidec_isDirHigh();
bool          nidec_isBrakeHigh();
bool          nidec_isInvertPwm();
