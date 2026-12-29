// Control brick: the master effect seen from core 0 (CTL-009).
//
// Settings -> fx_controls_t -> the engine (fx_engine_set_controls; fx_engine_load when the effect changes, which
// fades the wet out and in). Engaging opens the input gate in audio.c; disengaging closes it and the tails ring
// out (echo-out, reverb-out) or the repeat stops. The beat clock goes to core 1 through fx/transport.

#ifndef MASTER_H
#define MASTER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "settings.h"
#include "tempo.h"

void master_init(int16_t *arena, uint32_t words, const settings_t *s, float bpm);

// after any settings change, and when the tempo moves (the effects derive their times from it)
void master_apply(const settings_t *s, float bpm);

void master_set_engaged(bool on);
bool master_engaged(void);

// every few milliseconds: converts the tempo's beat clock to audio frames for core 1
void master_publish_transport(const tempo_t *t, int64_t now_us);

// panel knob (LEVEL, FEEDBACK / DECAY, TONE; ADR-015) -> the effect's knob index (0 LEVEL, 1 tone, 2 feedback)
extern const uint8_t master_panel_knob[3];

// names for the display
const char *master_name(int type);  // 0 = "OFF"
const char *master_knob_name(int type, int knob);
const char *master_knob_short(int type, int knob);  // "LVL", "FB", "TONE", ...
const char *master_variant_name(int type, int variant);
int master_variant_count(int type);
// the division as the user reads it: "1/8", "1/8T", "1/8.", "FREE", "2 BAR" (repeat); for the filter the sweep
// length ("2 BAR")
void master_division_text(int type, int division, char *out, size_t n);
void division_text(int division, char *out, size_t n);

#endif
