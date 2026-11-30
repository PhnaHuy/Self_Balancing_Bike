# Self-Balancing Bike — Firmware Documentation

## Tổ chức thư mục `firmware/`

```text
firmware/
│
├── platformio.ini              # Cấu hình PlatformIO đa môi trường (multi-env)
├── README.md                   # Tài liệu kỹ thuật đầy đủ (file này)
│
└── src/
    ├── shared/                 # Module dùng chung cho chương trình chính (và test_nidec)
    │   ├── config.h            # Hằng số chân GPIO, baudrate (9600), timing, giới hạn an toàn
    │   ├── imu.h / imu.cpp     # M4: MPU6050 I2C 100kHz, Complementary Filter, CAL
    │   ├── pid.h / pid.cpp     # M5: PID Controller 100Hz, Anti-Windup, D-term theo gyroRate
    │   ├── nidec_pwm.h / .cpp  # Driver PWM bánh đà Nidec 24H (D3), INV & giảm tốc mượt millis()
    │   ├── actuators.h / .cpp  # M6: Nidec 24H (PWM), L298N (bánh sau), Servo (lái)
    │   ├── comm.h / comm.cpp   # M7: Parser lệnh \n (buffer tĩnh), telemetry D:...
    │   └── eeprom_store.h/.cpp # M7: Đọc/ghi EEPROM (PID, góc offset, gyro bias) kèm isfinite()
    │
    ├── main/                   # [env:main] Chương trình chính tích hợp đầy đủ M4–M7
    │   └── main.cpp
    │
    ├── test_hc05/              # [env:test_hc05] Test Bluetooth HC-05 hai chiều (9600 baud)
    │   └── main.cpp
    │
    ├── test_mpu6050/           # [env:test_mpu6050] Test cảm biến MPU6050 (9600 baud)
    │   └── main.cpp
    │
    ├── test_nidec/             # [env:test_nidec] Test bánh đà Nidec 24H PWM + giảm tốc mượt
    │   └── main.cpp
    │
    └── test_servo/             # [env:test_servo] Test Servo lái, tương thích Controller App
        └── main.cpp
```

---

## Sơ đồ chân GPIO (Arduino Uno R3)

| Chân | Tín hiệu | Thiết bị | Ghi chú |
|------|----------|----------|---------|
| `D0` (RX) | UART RX | HC-05 TX | Rút HC-05 khi nạp code! |
| `D1` (TX) | UART TX | HC-05 RX | Qua cầu phân áp 5V ➔ 3.3V |
| `D2` | — | — | Không dùng feedback FG/HU/HV/HW |
| `D3` | Nidec PWM | Nidec 24H | Timer2 OC2B (`analogWrite`), hỗ trợ đảo xung `INV` |
| `D4` | Nidec DIR | Nidec 24H | Chiều quay bánh đà (`HIGH` / `LOW`) |
| `D5` | Nidec BRAKE | Nidec 24H | Phanh / Nhả phanh |
| `D6` | L298N ENA (PWM) | L298N | Timer0 OC0A, PWM tốc độ bánh sau |
| `D7` | L298N IN1 | L298N | Chiều quay H-Bridge |
| `D8` | L298N IN2 | L298N | Chiều quay H-Bridge |
| `D9` | Servo PWM | Motor Servo | Timer1 OC1A, thư viện `Servo.h` |
| `A4` | SDA | MPU6050 | I2C Data (`100kHz`) |
| `A5` | SCL | MPU6050 | I2C Clock (`100kHz`) |

> **Lưu ý đấu dây và Timer:** Nidec PWM dùng `D3` (Timer2 OC2B); L298N ENA dùng `D6` (Timer0 OC0A); Servo dùng `D9` (Timer1). Không thay đổi prescaler Timer0 để giữ chính xác `millis()`/`micros()` và PWM L298N.

> **Điều khiển Nidec 24H055M020:** Firmware dùng chung `shared/nidec_pwm` với chế độ PWM (`analogWrite` trên `D3`), hỗ trợ cờ đảo xung `INV` (`255 - duty` qua `NIDEC_DEFAULT_INVERT_PWM` trong `config.h`) và giảm tốc dần không chặn (`millis()`, bước `5` mỗi `20ms`). Trong chương trình chính, đầu ra PID được kẹp trong `[-200, +200]` (`NIDEC_PWM_MAX_OUT`) và ánh xạ trực tiếp sang `DIR` (`D4`), nhả `BRAKE` (`D5`), và xung PWM trên `D3`. Khi kích hoạt Fail-Safe (`|angle| > 35°`), bánh đà giảm tốc mượt về `0` rồi mới đóng phanh để hạn chế giật/lắc khung xe.

---

## Quy tắc nguồn điện an toàn (3S 18650)

> [!CAUTION]
> Nguồn 3S 18650: **11.1V–12.6V**. Kiểm tra cực (`+`/`-`) bằng đồng hồ trước khi cấp nguồn!

| Nguồn | Dùng cho | IC ổn áp | Tụ lọc | Lưu ý |
|-------|----------|----------|--------|-------|
| 12V từ 3S | Nidec 24H055M020 | Không (cấp trực tiếp) | — | Nidec chịu được 12V |
| 12V từ 3S | L298N (EXT 12V) | Không | — | Giới hạn PWM tối đa `180/255` (~70% duty) |
| 5V riêng | Motor Servo | **L7805** | `0.33µF` (in) + `0.1µF` (out) + tản nhiệt | Dòng Servo peak 500mA–1A |
| 5V USB | Arduino Uno | Regulator on-board | — | Chỉ dùng khi debug/nạp code |

> **Lý do tách nguồn Servo qua L7805:**
> Servo có dòng khởi động lên đến 1A. Nếu dùng chung 5V với Arduino, áp sụt có thể gây reset MCU hoặc treo bus I2C lúc khởi động. L7805 cần tản nhiệt khi Servo chạy liên tục.
> **Nối chung `GND` là bắt buộc** giữa L7805-GND, Arduino-GND, L298N-GND, Nidec-GND và pin 3S.

---

## Giao thức Serial / Bluetooth HC-05

**Baudrate thống nhất:** **`9600` bps** (khớp mặc định HC-05 chế độ data, tất cả các bài test và `controller_app/`).  
Mọi bản tin kết thúc bằng `\n` (bỏ qua `\r`), số thực dùng dấu chấm thập phân (`.`).

| Chiều | Lệnh | Định dạng | Ví dụ |
|-------|------|-----------|-------|
| App ➔ Arduino | Di chuyển & lái | `M:<speed>,<angle>\n` | `M:150,90\n` |
| App ➔ Arduino | Cập nhật PID | `P:<Kp>,<Ki>,<Kd>\n` | `P:35.00,0.60,1.25\n` |
| App ➔ Arduino | Hiệu chuẩn | `CAL\n` | `CAL\n` |
| App ➔ Arduino | Lưu EEPROM | `SAVE\n` | `SAVE\n` |
| Arduino ➔ App | Telemetry (20Hz) | `D:<angle>,<gyro>,<pwm_wheel>\n` | `D:-0.45,1.20,85\n` |
| Arduino ➔ App | Phản hồi hệ thống | `OK:<msg>\n` / `WARN:<msg>\n` / `ERROR:<msg>\n` | `OK:READY\n` |

---

## Hướng dẫn Build, Nạp và Test

### Yêu cầu
* **PlatformIO Core** (đã cài qua pip): `python -m platformio --version`
* VS Code với extension **PlatformIO IDE** (tùy chọn, dùng được cả CLI)

### Lệnh Build và Nạp từ Terminal VS Code

```powershell
# Di chuyển vào thư mục firmware
cd firmware

# Build cả 5 môi trường cùng lúc
python -m platformio run -e main -e test_hc05 -e test_mpu6050 -e test_nidec -e test_servo

# Nạp chương trình chính lên Arduino (thay COM8 đúng cổng)
python -m platformio run -e main --target upload --upload-port COM8

# Nạp từng chương trình test độc lập
python -m platformio run -e test_hc05    --target upload --upload-port COM8
python -m platformio run -e test_mpu6050 --target upload --upload-port COM8
python -m platformio run -e test_nidec   --target upload --upload-port COM8
python -m platformio run -e test_servo   --target upload --upload-port COM8

# Mở Serial Monitor (tất cả đều dùng 9600 baud)
python -m platformio device monitor -e main          # 9600 baud
python -m platformio device monitor -e test_hc05     # 9600 baud
python -m platformio device monitor -e test_mpu6050  # 9600 baud
python -m platformio device monitor -e test_nidec    # 9600 baud
python -m platformio device monitor -e test_servo    # 9600 baud
```

### Quy trình test đề xuất (theo thứ tự)

1. **`test_mpu6050` (9600 baud):**
   * Xác nhận I2C `100kHz` kết nối được tại `0x68` (tự in giá trị `WHO_AM_I` và bỏ qua kiểm tra cứng nếu là chip clone).
   * Kiểm tra hướng trục nghiêng; giữ cảm biến đứng yên rồi gửi `CAL` để hiệu chuẩn offset và gyro bias (các lệnh hỗ trợ: `CAL`, `FLIP`, `COMP`, `RAW`).
   * Có thể kết nối trực tiếp `controller_app/` ở `9600` baud để quan sát biểu đồ góc nghiêng (`pwm_wheel = 0`).

2. **`test_nidec` (9600 baud — đặt xe trên giá đỡ):**
   * Kiểm tra điều khiển PWM trên `D3`, chiều `D4`, phanh `D5` bằng các lệnh:
     * `PWM:<0..255>` — đặt mức PWM trên `D3` (áp dụng chế độ `INV` hiện tại).
     * `STOP` — giảm tốc dần PWM về `0` không chặn (`millis()`).
     * `BRAKE:0` | `BRAKE:1` — đặt chân `D5` (`LOW`/`HIGH`); tự giảm tốc về `0` trước nếu motor đang quay.
     * `DIR:0` | `DIR:1` — đặt chân `D4` (`LOW`/`HIGH`); tự giảm tốc về `0` trước nếu motor đang quay.
     * `INV` — bật/tắt đảo xung (`255 - duty`).
     * `STATUS` — in trạng thái `mode`, `cur`, `target`, `dir`, `brake`, `inv`.
   * Xác nhận xem phần cứng Nidec cần `INV=ON` hay `INV=OFF` để đồng bộ hằng số `NIDEC_DEFAULT_INVERT_PWM` trong `shared/config.h`.

3. **`test_hc05` (9600 baud):**
   * Ghép nối HC-05, kết nối `controller_app/` ở `9600` baud.
   * Kiểm tra chiều nhận telemetry giả `D:0.00,0.00,255\n` (1Hz) và chiều gửi lệnh hai chiều (`PING` ➔ `PONG`, `STATUS`, hoặc chuỗi bất kỳ ➔ `ECHO:...`).

4. **`test_servo` (9600 baud):**
   * Nạp `test_servo`, kết nối `controller_app/` ở `9600` baud. Dùng nút trái/phải hoặc phím `A`/`D` (hoặc mũi tên) để kiểm tra servo bẻ lái trong giới hạn cơ khí `45°–135°` (bỏ qua tốc độ).
   * Trên Serial Monitor hỗ trợ: `LEFT`, `RIGHT`, `CENTER`, `ANGLE:<deg>`, `STATUS`.

5. **`main` (9600 baud):**
   * Nạp chương trình chính (`comm_init()` ➔ `imu_init()` ➔ `actuators_init()`), chu kỳ vòng lặp PID `10ms` (100Hz), telemetry `50ms` (20Hz).
   * Kết nối `controller_app/` ở `9600` baud, giữ xe đứng thẳng trên giá đỡ và gửi `CAL`, kiểm tra đồ thị góc nghiêng, tinh chỉnh `Kp/Ki/Kd` (`P:...`), sau đó gửi `SAVE` để lưu vào EEPROM.

---

## Lưu ý đấu nối trước khi cấp nguồn

> [!WARNING]
> **Rút cáp HC-05 khỏi `D0`/`D1` mỗi khi nạp code!** HC-05 dùng chung chân UART phần cứng với bộ nạp USB-Serial. Nếu để HC-05 khi nạp sẽ gây xung đột và lỗi nạp.

> [!IMPORTANT]
> **Checklist trước khi cấp nguồn 3S:**
> - [ ] Xe đặt trên giá đỡ, bánh đà không chạm đất và tránh xa tay/vật cản
> - [ ] Nối chung `GND` giữa pin 3S, L7805, Arduino, L298N và Nidec 24H
> - [ ] L7805 có tụ lọc (`0.33µF` input, `0.1µF` output) và tản nhiệt
> - [ ] Chân Nidec PWM/DIR/BRAKE đúng `D3`/`D4`/`D5`
> - [ ] Chân L298N ENA/IN1/IN2 đúng `D6`/`D7`/`D8`
> - [ ] Servo gắn vào `D9`, cấp nguồn 5V riêng từ L7805 (không lấy từ 5V Arduino)
> - [ ] HC-05 `TX` ➔ `D0(RX)`, `RX` ➔ `D1(TX)` qua cầu phân áp (HC-05 RX chịu 3.3V; `D1` Arduino là 5V)
