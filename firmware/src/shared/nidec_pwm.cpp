// =============================================================================
// nidec_pwm.cpp — Driver dùng chung cho động cơ bánh đà Nidec 24H055M020
// =============================================================================
#include "nidec_pwm.h"
#include "config.h"

static NidecModeType      g_mode         = NIDEC_MODE_STOP;
static uint8_t            g_rawVal       = 0;
static uint8_t            g_targetRawVal = 0;
static bool               g_decelActive  = false;
static bool               g_invertPwm    = NIDEC_DEFAULT_INVERT_PWM;
static bool               g_dirHigh      = true;
static bool               g_pendingDir   = true;
static NidecPendingAction g_pendingAct   = NIDEC_PENDING_NONE;
static uint32_t           g_lastDecelMs  = 0;

static void finishPendingActionIfStopped() {
    if (g_rawVal != 0 || g_decelActive) {
        return;
    }

    if (g_pendingAct == NIDEC_PENDING_DIR) {
        g_dirHigh = g_pendingDir;
        digitalWrite(PIN_NIDEC_DIR, g_dirHigh ? HIGH : LOW);
    }

    g_pendingAct = NIDEC_PENDING_NONE;
}

void nidec_pwm_init() {
    pinMode(PIN_NIDEC_DIR, OUTPUT);
    pinMode(PIN_NIDEC_PWM, OUTPUT);

    g_dirHigh    = true;
    g_invertPwm  = NIDEC_DEFAULT_INVERT_PWM;
    g_pendingAct = NIDEC_PENDING_NONE;

    digitalWrite(PIN_NIDEC_DIR, HIGH);
    nidec_applyImmediatePwm(0);
}

void nidec_writePwmPin(uint8_t duty) {
    uint8_t outDuty = g_invertPwm ? (uint8_t)(255 - duty) : duty;
    analogWrite(PIN_NIDEC_PWM, outDuty);
}

void nidec_applyImmediatePwm(uint8_t duty) {
    g_rawVal       = duty;
    g_targetRawVal = duty;
    g_decelActive  = false;

    if (duty == 0) {
        g_mode = NIDEC_MODE_STOP;
        nidec_writePwmPin(0);
    } else {
        g_mode = NIDEC_MODE_PWM;
        nidec_writePwmPin(duty);
    }
}

void nidec_startSmoothStop(NidecPendingAction nextAct) {
    g_pendingAct = nextAct;
    if (g_rawVal == 0) {
        g_targetRawVal = 0;
        g_decelActive  = false;
        g_mode         = NIDEC_MODE_STOP;
        nidec_writePwmPin(0);
        finishPendingActionIfStopped();
        return;
    }

    g_targetRawVal = 0;
    g_decelActive  = true;
    g_lastDecelMs  = millis();
}

void nidec_updateDecel(uint32_t nowMs) {
    if (!g_decelActive) {
        return;
    }
    if ((nowMs - g_lastDecelMs) < NIDEC_DECEL_INTERVAL_MS) {
        return;
    }
    g_lastDecelMs = nowMs;

    if (g_rawVal > g_targetRawVal) {
        uint8_t diff = g_rawVal - g_targetRawVal;
        g_rawVal -= (diff < NIDEC_DECEL_STEP_PWM) ? diff : NIDEC_DECEL_STEP_PWM;
        nidec_writePwmPin(g_rawVal);
    }

    if (g_rawVal <= g_targetRawVal) {
        g_rawVal      = g_targetRawVal;
        g_decelActive = false;
        if (g_rawVal == 0) {
            g_mode = NIDEC_MODE_STOP;
            nidec_writePwmPin(0);
            finishPendingActionIfStopped();
        } else {
            g_mode = NIDEC_MODE_PWM;
            nidec_writePwmPin(g_rawVal);
        }
    }
}

void nidec_requestDir(bool dirHigh) {
    if (dirHigh == g_dirHigh && g_rawVal == 0 && !g_decelActive) {
        return;
    }
    if (g_rawVal > 0 || g_decelActive) {
        g_pendingDir = dirHigh;
        nidec_startSmoothStop(NIDEC_PENDING_DIR);
    } else {
        g_dirHigh = dirHigh;
        digitalWrite(PIN_NIDEC_DIR, g_dirHigh ? HIGH : LOW);
    }
}

bool nidec_toggleInvertPwm() {
    g_invertPwm = !g_invertPwm;
    nidec_writePwmPin(g_rawVal);
    return g_invertPwm;
}

void nidec_setWheelCmd(int16_t wheelCmd) {
    wheelCmd = (int16_t)constrain(wheelCmd, -NIDEC_PWM_MAX_OUT, NIDEC_PWM_MAX_OUT);
    g_pendingAct = NIDEC_PENDING_NONE;
    g_decelActive = false;

    if (wheelCmd == 0) {
        nidec_applyImmediatePwm(0);
        return;
    }

    // Khớp cực tính DIR của balance_wheel.cpp: sp > 0 -> LOW, sp <= 0 -> HIGH
    bool requestedDirHigh = (wheelCmd <= 0);
    if (requestedDirHigh != g_dirHigh) {
        g_dirHigh = requestedDirHigh;
        digitalWrite(PIN_NIDEC_DIR, g_dirHigh ? HIGH : LOW);
    }

    uint8_t duty = (uint8_t)constrain(abs(wheelCmd), 0, NIDEC_PWM_MAX_OUT);
    nidec_applyImmediatePwm(duty);
}

NidecModeType nidec_getMode()       { return g_mode; }
bool          nidec_isDecelActive() { return g_decelActive; }
uint8_t       nidec_getCurrentPwm() { return g_rawVal; }
uint8_t       nidec_getTargetPwm()  { return g_targetRawVal; }
bool          nidec_isDirHigh()     { return g_dirHigh; }
bool          nidec_isInvertPwm()   { return g_invertPwm; }

int16_t nidec_getSignedPwm() {
    if (g_rawVal == 0) return 0;
    return g_dirHigh ? (int16_t)g_rawVal : -(int16_t)g_rawVal;
}
