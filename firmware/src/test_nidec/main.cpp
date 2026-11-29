// =============================================================================
// test_nidec/main.cpp — Test PWM + giảm tốc an toàn cho Nidec 24H055M020
// Chân: D3 (PWM), D4 (DIR), D5 (BRAKE) — dùng chung driver shared/nidec_pwm
// Serial Monitor: 9600 baud, chọn Newline (\n) hoặc CRLF
//
// Lệnh test:
//   PWM:<0..255>      -> đặt mức PWM trên D3 (dùng chế độ INV hiện tại)
//   STOP              -> giảm tốc dần PWM về 0 (không chặn bằng millis())
//   BRAKE:0 | BRAKE:1 -> đặt chân D5 = LOW (0) hoặc HIGH (1)
//   DIR:0 | DIR:1     -> đặt chân D4 = LOW (0) hoặc HIGH (1)
//   INV               -> đảo/không đảo giá trị duty (255 - val) ở chế độ PWM
//   STATUS            -> in trạng thái hiện tại
// =============================================================================
#include <Arduino.h>
#include "../shared/nidec_pwm.h"

static char    g_rxBuf[32];
static uint8_t g_rxIdx = 0;

static void printStatus() {
    Serial.print(F("STATUS: mode="));
    if (nidec_isDecelActive()) Serial.print(F("DECEL"));
    else if (nidec_getMode() == NIDEC_MODE_STOP) Serial.print(F("STOP"));
    else Serial.print(F("PWM"));

    Serial.print(F(" cur="));
    Serial.print(nidec_getCurrentPwm());
    Serial.print(F(" target="));
    Serial.print(nidec_getTargetPwm());
    Serial.print(F(" dir="));
    Serial.print(nidec_isDirHigh() ? 1 : 0);
    Serial.print(F(" brake="));
    Serial.print(nidec_isBrakeHigh() ? 1 : 0);
    Serial.print(F(" inv="));
    Serial.println(nidec_isInvertPwm() ? F("ON") : F("OFF"));
}

static void processCmd(char* cmd) {
    if (strcmp(cmd, "STOP") == 0) {
        if (nidec_getCurrentPwm() > 0) {
            Serial.println(F("STOPPING (SMOOTH DECEL)..."));
        } else {
            Serial.println(F("MODE=STOP"));
        }
        nidec_startSmoothStop(NIDEC_PENDING_NONE);
    } else if (strcmp(cmd, "INV") == 0) {
        bool inv = nidec_toggleInvertPwm();
        Serial.print(F("INV="));
        Serial.println(inv ? F("ON") : F("OFF"));
    } else if (strcmp(cmd, "STATUS") == 0) {
        printStatus();
    } else if (strncmp(cmd, "PWM:", 4) == 0) {
        int v = constrain(atoi(cmd + 4), 0, 255);
        if (v == 0) {
            if (nidec_getCurrentPwm() > 0) {
                Serial.println(F("STOPPING (SMOOTH DECEL)..."));
            } else {
                Serial.println(F("MODE=STOP"));
            }
            nidec_startSmoothStop(NIDEC_PENDING_NONE);
        } else {
            nidec_applyImmediatePwm((uint8_t)v);
            uint8_t raw = nidec_getCurrentPwm();
            bool inv = nidec_isInvertPwm();
            Serial.print(F("MODE=PWM raw="));
            Serial.print(raw);
            Serial.print(F(" out="));
            Serial.print(inv ? (uint8_t)(255 - raw) : raw);
            Serial.println(inv ? F(" (INV)") : F(" (NORM)"));
        }
    } else if (strncmp(cmd, "BRAKE:", 6) == 0) {
        bool newBrake = (atoi(cmd + 6) != 0);
        if (nidec_getCurrentPwm() > 0 || nidec_isDecelActive()) {
            Serial.println(F("STOPPING BEFORE BRAKE..."));
            nidec_requestBrake(newBrake);
        } else {
            nidec_requestBrake(newBrake);
            Serial.print(F("BRAKE="));
            Serial.println(nidec_isBrakeHigh() ? 1 : 0);
        }
    } else if (strncmp(cmd, "DIR:", 4) == 0) {
        bool newDir = (atoi(cmd + 4) != 0);
        if (nidec_getCurrentPwm() > 0 || nidec_isDecelActive()) {
            Serial.println(F("STOPPING BEFORE DIR..."));
            nidec_requestDir(newDir);
        } else {
            nidec_requestDir(newDir);
            Serial.print(F("DIR="));
            Serial.println(nidec_isDirHigh() ? 1 : 0);
        }
    } else {
        Serial.print(F("UNKNOWN:"));
        Serial.println(cmd);
    }
}

void setup() {
    Serial.begin(9600);
    nidec_pwm_init();

    Serial.println(F("NIDEC 24H055M020 PWM DECEL TEST READY"));
    Serial.println(F("CMD: PWM:<0..255> | STOP | BRAKE:<0|1> | DIR:<0|1> | INV | STATUS"));
}

void loop() {
    while (Serial.available() > 0) {
        char c = (char)Serial.read();
        if (c == '\r') continue;
        if (c == '\n') {
            g_rxBuf[g_rxIdx] = '\0';
            if (g_rxIdx > 0) processCmd(g_rxBuf);
            g_rxIdx = 0;
        } else if (g_rxIdx < sizeof(g_rxBuf) - 1) {
            g_rxBuf[g_rxIdx++] = c;
        } else {
            g_rxIdx = 0;
        }
    }

    bool decelBefore = nidec_isDecelActive();
    nidec_updateDecel(millis());
    bool decelAfter = nidec_isDecelActive();

    if (decelBefore && !decelAfter && nidec_getCurrentPwm() == 0) {
        Serial.println(F("MODE=STOP"));
        printStatus();
    }
}
