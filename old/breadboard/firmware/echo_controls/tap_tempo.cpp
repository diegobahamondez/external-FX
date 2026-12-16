// =============================================================================
//  tap_tempo.cpp
// =============================================================================
//  The interrupt takes the time of the FIRST falling edge only, then disarms.
//  The loop re-arms once the pin has been high for TAP_REARM_MS, so contact
//  bounce on press and on release can never count as a second tap.
// =============================================================================
#include "tap_tempo.h"
#include "config.h"

static volatile bool     armed     = true;
static volatile bool     pending   = false;
static volatile uint32_t edgeMicros = 0;

static uint32_t highSinceMs   = 0;
static uint32_t lastTapUs     = 0;
static bool     haveLastTap   = false;
static uint32_t intervals[TAP_AVERAGE];
static uint8_t  count         = 0;
static uint8_t  head          = 0;

static void tapIsr() {
    if (!armed) {
        return;
    }
    edgeMicros = micros();
    armed = false;
    pending = true;
}

void tapBegin() {
    pinMode(PIN_TAP, INPUT_PULLUP);   // works without the echo board's 10 k pull-up
    attachInterrupt(digitalPinToInterrupt(PIN_TAP), tapIsr, FALLING);
}

uint32_t tapLastMicros() {
    return lastTapUs;
}

TapEvent tapService(float &bpm) {
    // re-arm after a clean release
    uint32_t nowMs = millis();
    if (digitalRead(PIN_TAP) == HIGH) {
        if (nowMs - highSinceMs >= TAP_REARM_MS) {
            noInterrupts();
            armed = true;
            interrupts();
        }
    } else {
        highSinceMs = nowMs;
    }

    noInterrupts();
    bool got = pending;
    uint32_t t = edgeMicros;
    pending = false;
    interrupts();
    if (!got) {
        return TAP_NONE;
    }

    TapEvent result = TAP_FIRST;
    if (haveLastTap) {
        uint32_t interval = t - lastTapUs;
        if (interval > TAP_TIMEOUT_MS * 1000UL) {
            count = 0;                                   // too long: new sequence
        } else {
            if (count > 0) {
                uint32_t sum = 0;
                for (uint8_t i = 0; i < count; i++) {
                    sum += intervals[i];
                }
                uint32_t avg = sum / count;
                if (interval > avg + avg / 3 || interval < avg - avg / 3) {
                    count = 0;                           // tempo changed: restart averaging
                    head = 0;
                }
            }
            intervals[head] = interval;
            head = (head + 1) % TAP_AVERAGE;
            if (count < TAP_AVERAGE) {
                count++;
            }
            uint32_t sum = 0;
            for (uint8_t i = 0; i < count; i++) {
                sum += intervals[i];
            }
            float avgUs = (float)sum / count;
            bpm = constrain(60.0e6 / avgUs, BPM_MIN, BPM_MAX);
            result = TAP_TEMPO;
        }
    }
    lastTapUs = t;
    haveLastTap = true;
    return result;
}
