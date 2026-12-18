// Shared by every effect table (the DSP brick's fx_table.c, the control brick's master_table.c): the note
// divisions of docs/interfaces/ICD-3-dsp-brick-i2c.md and the laws the effects share. The division index is part
// of the I2C protocol: do not reorder.

#include <math.h>

#include "fx.h"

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
