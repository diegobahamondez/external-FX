// DSP brick: the effect list. The note divisions and shared laws are in fx_common.c.
// Effect numbers (1-based) are what the LED blink code and the I2C EFFECT register show. Append new effects at
// the end so saved settings and the control brick's names keep their meaning.

#include "fx.h"

extern const fx_def_t fx_reverb;
extern const fx_def_t fx_delay;

const fx_def_t *const fx_table[] = {
    &fx_reverb,  // 1 rEv
    &fx_delay,   // 2 dLY
};
const uint8_t fx_count = sizeof(fx_table) / sizeof(fx_table[0]);
