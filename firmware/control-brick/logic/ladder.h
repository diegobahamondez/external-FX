// Control brick: LADDER / BTN decoding (docs/interfaces/ICD-1-brick-connector.md section 6, ADR-004).
//
// LADDER: +3V3 -> R15 4.7 k (sense) -> node -> 1 k + 1 k per brick -> D GND in the end cap. The ADC reference is
// +3V3 too, so the readings are ratiometric: only the resistor values matter.
// BTN: a PT2399 brick's DIV- ties BTN to the ladder at its left end, DIV+ at its middle; R16 1 M to GND and
// C8 10 nF on the control brick. One button at a time.
//
// Portable C (no SDK): host-tested in test/host_tests.c.

#ifndef LADDER_H
#define LADDER_H

#include <stdbool.h>
#include <stdint.h>

#define LADDER_MAX_BRICKS 5
#define LADDER_ADC_FULL 4095

// ladder_decode_count() results besides 0..5
#define LADDER_NO_END_CAP (-1)  // node floats at +3V3: no end cap (or a broken ladder)
#define LADDER_TOO_MANY (-2)    // 6 bricks or more: beyond the SEL lines (ICD-1 6)
#define LADDER_BETWEEN (-3)     // between two windows: a moving reading, try again

typedef struct {
    float r_sense;      // ohm, R15
    float r_brick_half; // ohm, each of the two resistors per brick
    float r_btn_load;   // ohm, R16 on BTN (loads the node while a button is held)
} ladder_params_t;

extern const ladder_params_t ladder_default_params;

// expected LADDER reading for n bricks (0..), ADC counts
float ladder_expected_count(const ladder_params_t *p, int n_bricks);

// expected BTN reading for a button of brick `position` (1 = next to the control brick), `plus` = DIV+
float ladder_expected_button(const ladder_params_t *p, int n_bricks, int position, bool plus);

// brick count 0..5 from a LADDER reading, or one of the LADDER_* codes
int ladder_decode_count(const ladder_params_t *p, uint16_t adc);

// which button a BTN reading is: false when idle or between windows
bool ladder_decode_button(const ladder_params_t *p, int n_bricks, uint16_t adc, int *position, bool *plus);

// ---------------------------------------------------------------- debounced readers (call at 1 kHz)

// LADDER: the count must stay in one window for `settle_ms` before it is reported (rejects a press on BTN
// pulling the node for a moment, and the 0.5 ms RC at start-up)
typedef struct {
    int candidate;
    int stable;     // reported value, LADDER_BETWEEN until the first settle
    uint16_t same_ms;
    uint16_t settle_ms;
} ladder_count_filter_t;

void ladder_count_filter_init(ladder_count_filter_t *f, uint16_t settle_ms);
// returns true when the stable value changed
bool ladder_count_filter_feed(ladder_count_filter_t *f, const ladder_params_t *p, uint16_t adc);

// BTN: a press is reported once, after its window has held for `settle_ms`; the next press needs BTN idle for
// `release_ms` first. With 10 nF the released level slides down through the lower buttons' windows in about
// 11 ms each (analyses 2), so settle_ms must stay above that.
typedef struct {
    uint16_t settle_ms, release_ms;
    int cand_pos;
    bool cand_plus;
    uint16_t cand_ms;
    uint16_t idle_ms;
    bool armed;  // idle long enough: the next stable window is a new press
} ladder_button_filter_t;

void ladder_button_filter_init(ladder_button_filter_t *f, uint16_t settle_ms, uint16_t release_ms);
// returns true once per press, with the brick position and button
bool ladder_button_filter_feed(ladder_button_filter_t *f, const ladder_params_t *p, int n_bricks, uint16_t adc,
                               int *position, bool *plus);

#endif
