// DSP brick: the four pots and the DIV- / DIV+ buttons.

#ifndef CONTROLS_H
#define CONTROLS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    BTN_EV_NONE = 0,
    BTN_EV_MINUS,         // DIV- pressed and released alone
    BTN_EV_PLUS,          // DIV+ pressed and released alone
    BTN_EV_BOTH_SHORT,    // both pressed together, released before 2 s
    BTN_EV_BOTH_LONG,     // both held 2 s (sent once, while still held)
} button_event_t;

void controls_init(void);

// call every millisecond: reads one pot (round robin) and debounces the buttons
void controls_poll_1ms(void);

// knob position 0..1, clockwise = 1, smoothed with hysteresis
float controls_knob(int index);
// true once since the last call if any knob moved beyond the hysteresis
bool controls_knobs_changed(void);

button_event_t controls_next_event(void);

#endif
