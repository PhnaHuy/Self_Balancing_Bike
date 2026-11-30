#include "comm.h"
#include "config.h"
#include <stdlib.h>

static char    g_buf[CMD_BUFFER_SIZE];
static uint8_t g_len = 0;
static bool    g_overflow = false;

void comm_init() { Serial.begin(HC05_BAUD_RATE); }

char* comm_readLine() {
    while (Serial.available() > 0) {
        char c = (char)Serial.read();
        if (c == '\r') continue;
        if (c == '\n') {
            bool valid = !g_overflow && g_len > 0;
            g_buf[g_len] = '\0';
            g_len = 0;
            g_overflow = false;
            if (valid) return g_buf;
        } else if (g_len < CMD_BUFFER_SIZE - 1) {
            g_buf[g_len++] = c;
        } else {
            g_overflow = true;  // bỏ cả dòng, kể cả phần đuôi
        }
    }
    return nullptr;
}

void comm_sendTelemetry(float angleDeg, float gyroDps, int16_t wheelPwm) {
    char a[10], g[10], line[32];
    dtostrf(constrain(angleDeg, -180.0f, 180.0f), 1, 2, a);
    dtostrf(constrain(gyroDps, -300.0f, 300.0f), 1, 2, g);
    int n = snprintf(line, sizeof(line), "D:%s,%s,%d\n", a, g, (int)wheelPwm);
    if (n > 0 && Serial.availableForWrite() >= n) Serial.write((const uint8_t*)line, n);
}

bool comm_parseFloats(const char* text, float* out, uint8_t n) {
    for (uint8_t i = 0; i < n; i++) {
        char* end = nullptr;
        float v = (float)strtod(text, &end);
        if (end == text || !isfinite(v)) return false;
        out[i] = v;
        if (i + 1 < n) {
            if (*end != ',') return false;
            text = end + 1;
        } else if (*end != '\0') {
            return false;
        }
    }
    return true;
}
