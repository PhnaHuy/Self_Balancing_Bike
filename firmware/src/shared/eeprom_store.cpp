#include "eeprom_store.h"
#include "config.h"
#include <EEPROM.h>

struct Record {
    uint8_t  magic;
    Settings data;
    uint8_t  checksum;
};

static uint8_t checksumOf(const Settings& s) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(&s);
    uint8_t c = 0x5A;
    for (size_t i = 0; i < sizeof(Settings); i++) c = (uint8_t)((c << 1) | (c >> 7)) ^ p[i];
    return c;
}

static bool inRange(float v, float lo, float hi) { return isfinite(v) && v >= lo && v <= hi; }

void eeprom_defaults(Settings& s) {
    memset(&s, 0, sizeof(s));
    s.gains.k1 = BAL_DEFAULT_K1;
    s.gains.k2 = BAL_DEFAULT_K2;
    s.gains.k3 = BAL_DEFAULT_K3;
    s.gains.kt = BAL_DEFAULT_KT;
    s.wheelSign = WHEEL_DEFAULT_SIGN;
    s.calibrated = false;
}

bool eeprom_load(Settings& s) {
    Record r;
    EEPROM.get(EEPROM_ADDR_DATA, r);
    if (r.magic != EEPROM_VALID_MAGIC || r.checksum != checksumOf(r.data)) return false;
    const Settings& d = r.data;
    if (!inRange(d.gains.k1, 0, BAL_K1_MAX) || !inRange(d.gains.k2, 0, BAL_K2_MAX) ||
        !inRange(d.gains.k3, 0, BAL_K3_MAX) || !inRange(d.gains.kt, 0, BAL_KT_MAX) ||
        !inRange(d.angleOffset, -CAL_MAX_OFFSET_DEG, CAL_MAX_OFFSET_DEG) ||
        !inRange(d.gyroBias, -50, 50) || (d.wheelSign != 1 && d.wheelSign != -1)) return false;
    s = d;
    return true;
}

void eeprom_save(const Settings& s) {
    Record r;
    r.magic = EEPROM_VALID_MAGIC;
    r.data = s;
    r.checksum = checksumOf(r.data);
    EEPROM.put(EEPROM_ADDR_DATA, r);
}
