// eeprom_store.h — Lưu/đọc thông số, có magic + checksum + kiểm tra isfinite()
#pragma once
#include <Arduino.h>
#include "pid.h"

struct Settings {
    BalanceGains gains;
    float  angleOffset;
    float  gyroBias;
    int8_t wheelSign;
    bool   calibrated;
};

void eeprom_defaults(Settings& s);
bool eeprom_load(Settings& s);        // false: giữ nguyên s
void eeprom_save(const Settings& s);  // chặn vài chục ms, không gọi khi đang cân bằng
