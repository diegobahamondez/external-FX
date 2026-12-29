// Control brick: the master effects (CTL-009), in place of the DSP brick's fx_table.c. The engine, the echo and
// the reverb are the DSP brick's own code (firmware/dsp-brick/dsp), unchanged; the filter sweep and the beat
// repeat are the control brick's (fx_filter.c, fx_repeat.c).
//
// The order is the menu order and is stored in the settings: append only.

#include "master_fx.h"

extern const fx_def_t fx_delay;
extern const fx_def_t fx_filter;
extern const fx_def_t fx_repeat;
extern const fx_def_t fx_reverb;

const fx_def_t *const fx_table[] = {
    &fx_delay,   // 0 ECHO: the DSP brick's delay (stereo / ping-pong); disengaged = echo-out (tails ring on)
    &fx_filter,  // 1 FILTER: synced resonant sweep
    &fx_repeat,  // 2 REPEAT: beat repeat, 1/32 .. 4 bars (PSRAM)
    &fx_reverb,  // 3 REVERB: plate / hall; disengaged = reverb-out
};
const uint8_t fx_count = sizeof(fx_table) / sizeof(fx_table[0]);

static const float bar_beats[MASTER_BAR_DIVISIONS] = {
    1.0f * MASTER_BAR_BEATS,
    2.0f * MASTER_BAR_BEATS,
    4.0f * MASTER_BAR_BEATS,
};

uint8_t master_fx_division_count(uint8_t fx) {
    return (uint8_t)(fx_division_count + (fx == MASTER_FX_REPEAT ? MASTER_BAR_DIVISIONS : 0));
}

float master_division_beats(uint8_t division) {
    if (division < fx_division_count) {
        return fx_divisions[division].beats;
    }
    unsigned bar = (unsigned)(division - fx_division_count);
    return bar < MASTER_BAR_DIVISIONS ? bar_beats[bar] : 0.0f;
}
