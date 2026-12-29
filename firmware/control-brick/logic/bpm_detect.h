// Control brick: tempo detection from the BPM_ENV input (docs/design/control-brick.md section 7).
//
// Input: the ADC reading of GPIO42 (ADC2) at 2 kHz. The analog stage sums FX IN L + R, low-passes it at 120 Hz
// (-19.5 dB at 300 Hz) and centres it on 1.65 V, so the ADC sees the kick and the bass: about 0.5 V peak
// (620 counts) at 0 dBu.
//
//   2 kHz samples -> DC removal -> energy per 5 ms frame -> log -> rising slope = onset strength (200 Hz)
//                 -> exponentially weighted autocorrelation (time constant 3 s, updated every frame)
//                 -> every 0.25 s: score each tempo in the range by its autocorrelation at 1 to 4 periods (a bar),
//                    refine on the autocorrelation peaks, find the beat phase with a comb over the onsets
//
// The range is one octave, chosen in the menu (58-115, 78-155, 88-175, 98-195, as on DJ players): with the
// snare filtered out, a tempo and its double cannot be told apart reliably (hip-hop at 88 / drum and bass at
// 176), so the range decides the octave.
//                 -> locked when three successive estimates agree within 1 %
//
// No sensitivity setting: the log energy makes the onset strength independent of the level. Below about
// -40 dBu for 1 s the detector reports no signal and starts again from scratch when the music returns.
//
// Portable C with single-precision floats (the RP2350's FPU); host-tested in test/host_tests.c.

#ifndef BPM_DETECT_H
#define BPM_DETECT_H

#include <stdbool.h>
#include <stdint.h>

#define BPM_ADC_HZ 2000
#define BPM_DECIM 10
#define BPM_FRAME_HZ (BPM_ADC_HZ / BPM_DECIM)  // onset frames per second
#define BPM_HIST 1024                         // onset frames kept: 5.1 s
#define BPM_MAX_LAG 840                       // autocorrelation lags: a bar (4 periods) at 58 BPM
#define BPM_ESTIMATES 4

typedef struct {
    const char *name;
    float lo_bpm, hi_bpm;  // search range: one octave
    float centre_bpm;      // tie-breaker preference
} bpm_range_t;

#define BPM_RANGE_COUNT 4
#define BPM_RANGE_DEFAULT 1  // 78-155

typedef struct {
    bool signal;          // audio present at the send
    bool locked;          // tempo found and stable
    float bpm;            // latest estimate (0 before the first)
    float confidence;     // normalised autocorrelation at the beat period, 0..1
    uint32_t beat_sample; // ADC sample index (since bpm_init) of the most recent beat
} bpm_result_t;

typedef struct {
    bpm_range_t range;

    // conditioning (2 kHz)
    float dc;
    float frame_energy;
    int frame_fill;
    uint32_t samples;

    // onset strength (200 Hz)
    float log_s;        // smoothed log energy
    float log_hist[2];  // the two previous smoothed values
    float odf_mean;
    float level;        // smoothed energy, counts^2
    float odf[BPM_HIST];   // onset strength, raw, for the phase comb
    float x[BPM_HIST];     // onset strength minus its mean, for the autocorrelation
    uint32_t frames;       // frames since the last reset
    uint32_t frame_index;  // frames since init (time base of beat_sample)
    float acf[BPM_MAX_LAG + 1];

    // signal gate
    int quiet_frames;
    bool signal;

    // estimates
    int since_analysis;
    float est[BPM_ESTIMATES];
    int est_n;
    bpm_result_t result;
} bpm_detect_t;

extern const bpm_range_t bpm_ranges[BPM_RANGE_COUNT];

void bpm_init(bpm_detect_t *d, const bpm_range_t *range);
void bpm_set_range(bpm_detect_t *d, const bpm_range_t *range);

// One ADC sample (12-bit). Returns true every 0.25 s with a new result (also without signal: signal = false).
bool bpm_feed(bpm_detect_t *d, uint16_t adc);

const bpm_result_t *bpm_result(const bpm_detect_t *d);

#endif
