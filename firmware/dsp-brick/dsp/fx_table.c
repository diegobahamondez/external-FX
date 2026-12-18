// DSP brick: the effect list, note divisions and laws shared by the effects.
// Effect numbers (1-based) are what the LED blink code and the I2C EFFECT register show. Append new effects at
// the end so saved settings and the control brick's names keep their meaning.

#include <math.h>

#include "fx.h"

extern const fx_def_t fx_reverb;
extern const fx_def_t fx_delay;

const fx_def_t *const fx_table[] = {
    &fx_reverb,  // 1 rEv
    &fx_delay,   // 2 dLY
};
const uint8_t fx_count = sizeof(fx_table) / sizeof(fx_table[0]);

// DIV- / DIV+ step through these. Index 0 = FREE: knob 4 sets the time. Display text is for the control brick's
// 4-digit 7-segment display ("t" = triplet, "d" = dotted).
const fx_division_t fx_divisions[] = {
    {"FrEE", 0.0f},
    {"1-32", 0.125f},
    {"16t", 1.0f / 6.0f},
    {"1-16", 0.25f},
    {"8t", 1.0f / 3.0f},
    {"16d", 0.375f},
    {"1-8", 0.5f},
    {"4t", 2.0f / 3.0f},
    {"8d", 0.75f},
    {"1-4", 1.0f},
    {"2t", 4.0f / 3.0f},
    {"4d", 1.5f},
    {"1-2", 2.0f},
};
const uint8_t fx_division_count = sizeof(fx_divisions) / sizeof(fx_divisions[0]);

float fx_division_seconds(const fx_controls_t *ctl, float free_s, float max_s) {
    if (ctl->division == 0 || ctl->division >= fx_division_count || ctl->bpm < 20.0f) {
        return free_s;
    }
    float s = 60.0f / ctl->bpm * fx_divisions[ctl->division].beats;
    while (s > max_s) {
        s *= 0.5f;
    }
    return s;
}

float fx_tone_hz(float knob) {
    return 1500.0f * powf(16000.0f / 1500.0f, knob);
}
