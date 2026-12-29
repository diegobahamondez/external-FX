// Control brick: the 2 kHz sampler on core 0 (a hardware alarm interrupt).
//
// Every 500 us: the BPM_ENV ADC (2 kHz), then LADDER or BTN in turn (1 kHz each), one of the three knobs in turn
// (667 Hz each, averaged over 16: about 42 averages per second), the encoder and the four buttons. ADC samples go into rings the main loop drains; encoder detents and debounced button edges become
// events with their time. In the interrupt, so a main loop held up by the display or an I2C clock stretch
// (up to 50 ms, ICD-3) loses neither BPM samples nor encoder steps.

#ifndef SAMPLER_H
#define SAMPLER_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    KEY_TAP = 0,
    KEY_SYNC,
    KEY_AUTO,
    KEY_ENC,
    KEY_FX,  // FX ON (rev 0.8)
    KEY_COUNT,
} key_id_t;

typedef enum {
    IN_KEY_DOWN = 0,
    IN_KEY_UP,
    IN_ENC_STEP,  // delta = +1 / -1 per detent, +1 = clockwise
} input_kind_t;

typedef struct {
    uint8_t kind;
    uint8_t key;
    int8_t delta;
    int64_t t_us;  // key: time of the first sample of the new level (before the debounce); encoder: now
} input_event_t;

void sampler_start(void);

bool sampler_next_event(input_event_t *e);

// BPM_ENV samples in order; index counts every sample since the start (gaps are counted as lost)
bool sampler_next_bpm(uint16_t *adc);
uint32_t sampler_bpm_lost(void);

// time of the most recent BPM sample and its index (for converting the detector's sample index to time)
void sampler_bpm_clock(uint32_t *index, int64_t *t_us);

// LADDER and BTN at 1 kHz, as pairs
bool sampler_next_ladder(uint16_t *ladder, uint16_t *btn);

// the knobs' latest 12-bit averages (LEVEL, FEEDBACK, TONE); true when a new set arrived since the last call
bool sampler_knobs(uint16_t adc[3]);

// raw level of a key (for start-up gestures)
bool sampler_key_down(key_id_t k);

#endif
