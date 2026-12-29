// Control brick: encoder, button and knob decoding (portable, host-tested).
//
// The 2 kHz sampler feeds raw pin levels here. Encoder SW4 (Alps EC11E15244G1): 15 pulses and 30 detents per
// turn, so one detent is half a quadrature cycle and the encoder rests with A = B (00 or 11). A / B have
// 10 k / 10 nF on the board (0.1 ms), which leaves only the switch bounce to reject in software.

#ifndef INPUT_H
#define INPUT_H

#include <stdbool.h>
#include <stdint.h>

// ---------------------------------------------------------------- encoder
typedef struct {
    uint8_t prev;  // last AB state, bit 1 = A, bit 0 = B
    int8_t acc;    // valid transitions since the last detent
} enc_decoder_t;

void enc_decoder_init(enc_decoder_t *e, bool a, bool b);
// returns +1 / -1 at a detent (+1 = A leads B), 0 otherwise
int enc_decoder_feed(enc_decoder_t *e, bool a, bool b);

// ---------------------------------------------------------------- buttons
// Integrating debouncer: the state flips after `limit` consecutive samples at the new level.
typedef struct {
    uint8_t count;
    uint8_t limit;
    bool pressed;
} debounce_t;

void debounce_init(debounce_t *d, uint8_t limit);
// returns true when the debounced state changed
bool debounce_feed(debounce_t *d, bool raw_pressed);

// ---------------------------------------------------------------- encoder push gestures
// click      pressed and released within long_ms, not turned while held
// long       held long_ms without turning (reported while still held)
// push-turn  turned while held: the detents are reported as push-turn steps and the release does nothing
typedef enum {
    PUSH_EV_NONE = 0,
    PUSH_EV_CLICK,
    PUSH_EV_LONG,
} push_event_t;

typedef struct {
    bool down;
    bool turned;
    bool long_sent;
    uint32_t down_ms;
    uint32_t long_ms;
} push_gesture_t;

void push_gesture_init(push_gesture_t *g, uint32_t long_ms);
push_event_t push_gesture_edge(push_gesture_t *g, bool pressed, uint32_t now_ms);
push_event_t push_gesture_poll(push_gesture_t *g, uint32_t now_ms);
// call for every detent; returns true when the detent belongs to a push-turn
bool push_gesture_turn(push_gesture_t *g);

// ---------------------------------------------------------------- knobs
// A pot from +3V3 (the ADC reference) to GND (RV1-RV3, 50 k linear): 12-bit averages in, about 40 per second;
// percent 0-100 out. Smoothing with a time constant of about 0.1 s and a 0.75 % hysteresis, so a knob at rest does
// not flicker between two values; the last 1 % of the track at each end reads as 0 and 100.
typedef struct {
    float y;       // smoothed ADC value
    uint8_t out;   // percent
    bool started;
} knob_filter_t;

void knob_filter_init(knob_filter_t *k);
// returns true when the percent changed, and for the first sample
bool knob_filter_feed(knob_filter_t *k, uint16_t adc12);

#endif
