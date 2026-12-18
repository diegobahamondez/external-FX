// Control brick: the tempo and the beat clock (CTL-002, CTL-005, CTL-008).
//
// One tempo for the whole stack, from one of these sources:
//
//   AUTO    the detector (bpm_detect) is locked; the tempo and the beat phase follow it smoothly, and jump when
//           the music's tempo really changes (a new track)
//   HOLD    AUTO is on but the detector has lost the music (mixer at Dry, a break): the last tempo keeps running
//   TAP     two or more taps on TAP: the tempo of the taps (a line fitted through up to 8 taps). Tapping turns
//           AUTO off, so the detection cannot override what was tapped (CTL-002); AUTO turns it back on
//   MANUAL  nudged with the encoder (also turns AUTO off), or restored from the settings at power-up
//
// A single TAP after a pause of more than 2 s only moves the beat phase to the tap: "this is the beat".
// The beat clock is a tempo and the time of one beat (anchor); every later beat follows from them.
//
// Times are microseconds of the control brick's timer (64 bit). Portable C, host-tested.

#ifndef TEMPO_H
#define TEMPO_H

#include <stdbool.h>
#include <stdint.h>

#include "bpm_detect.h"

#define TEMPO_MIN_BPM 40.0f
#define TEMPO_MAX_BPM 250.0f
#define TEMPO_TAPS 8
#define TEMPO_TAP_TIMEOUT_US 2000000

typedef enum {
    TEMPO_SRC_NONE = 0,
    TEMPO_SRC_MANUAL,
    TEMPO_SRC_TAP,
    TEMPO_SRC_AUTO,
    TEMPO_SRC_HOLD,
} tempo_source_t;

typedef struct {
    float bpm;          // 0 = no tempo yet
    int64_t anchor_us;  // time of a beat
    tempo_source_t src;
    bool auto_on;

    // taps of the current sequence
    int64_t taps[TEMPO_TAPS];
    int n_taps;

    // AUTO tracking
    int disagree;        // successive locked estimates far from the current tempo
    float disagree_bpm;  // the tempo they agree on
    uint32_t changes;    // +1 whenever bpm or phase is set by a non-smooth event (for the UI and the bus)
} tempo_t;

void tempo_init(tempo_t *t, float saved_bpm, bool auto_on);

// TAP pressed at `now_us` (the debounced edge time). Returns true if it set a new tempo.
bool tempo_tap(tempo_t *t, int64_t now_us);

// encoder: change the tempo by delta BPM, keeping the beat phase continuous at now_us
void tempo_nudge(tempo_t *t, float delta_bpm, int64_t now_us);

void tempo_set_auto(tempo_t *t, bool on);

// A result of the detector; beat_us is the detector's beat time converted to this clock.
void tempo_detector(tempo_t *t, const bpm_result_t *r, int64_t beat_us, int64_t now_us);

// beats since the anchor at time t_us (can be negative before it) and the fraction of the current beat
int64_t tempo_beat_at(const tempo_t *t, int64_t t_us, float *frac);

// period of one beat, microseconds (0 without a tempo)
float tempo_period_us(const tempo_t *t);

const char *tempo_source_name(tempo_source_t s);

#endif
