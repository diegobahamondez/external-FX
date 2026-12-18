// Control brick: display and encoder (CTL-006, CTL-007, CTL-008).
//
// Home screen (landscape 320 x 240):
//   status bar   AUTO / SYNC state, four beat dots, warnings (NO END CAP, codec)
//   BPM          the tempo, 0.1 BPM, and where it comes from (AUTO, HOLD, TAP, MANUAL)
//   master       effect, division, level, ON when engaged; pop-ups (brick events, values) take this place
//   stack        one box per brick position: what is there and its division; "NO END CAP" when LADDER floats
//
// Encoder on the home screen:
//   turn         nudge the tempo, 0.1 BPM per detent (1 BPM when turned fast); switches AUTO off
//   push + turn  master level
//   click        engage / disengage the master effect (disengaged: echo and reverb tails ring out)
//   hold 0.6 s   menu
// In the menu: turn moves or changes, click enters / edits / confirms, hold goes back; 20 s idle closes it.

#ifndef UI_H
#define UI_H

#include <stdint.h>

#include "bus.h"
#include "sampler.h"

void ui_init(void);
void ui_boot_message(const char *line);  // before the main loop: a line on the start-up screen
void ui_input(const input_event_t *e);   // encoder detents and the encoder switch
void ui_bus_event(const bus_event_t *e);
void ui_popup(const char *title, const char *text, uint16_t colour);
void ui_poll(uint32_t now_ms);           // redraws what changed, at most every 33 ms

#endif
