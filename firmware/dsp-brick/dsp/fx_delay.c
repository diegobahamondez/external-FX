// DSP brick effect 2: tempo-synced delay. Variant 0 = stereo (L -> L, R -> R), variant 1 = ping-pong.
//
// Knobs: 1 LEVEL (engine), 2 TONE (low-pass in the feedback loop, 1.5-16 kHz, darker repeats),
// 3 FEEDBACK (0 - 95 %), 4 TIME (20 - 900 ms) when the division is FREE or no tempo is known; otherwise the time
// follows the tempo and the DIV- / DIV+ division. Time changes glide (about 40 ms), like a tape delay, instead
// of clicking.

#include <math.h>

#include "fx.h"

#define DELAY_MAX_S 0.9f
#define DELAY_MAX_SAMPLES ((int32_t)(DELAY_MAX_S * DSP_FS))
#define DELAY_MIN_S 0.02f

enum {
    C_TIME_Q8 = 0,  // delay in Q8 samples
    C_FEEDBACK,     // Q15
    C_DAMP_A,       // Q15
};

typedef struct {
    dsp_delay_t l, r;
    dsp_onepole_t damp_l, damp_r;
    int32_t time_q8, target_q8;
    int32_t feedback;
    uint8_t pingpong;
    uint8_t primed;  // first coefficients after init: jump to the time, no glide
} delay_t;

static bool delay_init(void *state, dsp_arena_t *arena, uint8_t variant) {
    delay_t *d = (delay_t *)state;
    memset(d, 0, sizeof(*d));
    d->pingpong = variant == 1;
    if (!dsp_delay_init(&d->l, arena, DELAY_MAX_SAMPLES + 1)) {
        return false;
    }
    if (!dsp_delay_init(&d->r, arena, DELAY_MAX_SAMPLES + 1)) {
        return false;
    }
    d->time_q8 = (int32_t)(0.3f * DSP_FS) << 8;
    d->target_q8 = d->time_q8;
    d->damp_l.a = Q15_ONE - 1;
    d->damp_r.a = d->damp_l.a;
    return true;
}

static void delay_derive(const fx_controls_t *ctl, fx_coefs_t *out) {
    memset(out, 0, sizeof(*out));
    float free_s = DELAY_MIN_S * powf(DELAY_MAX_S / DELAY_MIN_S, ctl->knob[3]);
    float t = fx_division_seconds(ctl, free_s, DELAY_MAX_S);
    int32_t q8 = (int32_t)lrintf(t * DSP_FS * 256.0f);
    if (q8 < (1 << 8)) {
        q8 = 1 << 8;
    }
    if (q8 > (DELAY_MAX_SAMPLES << 8)) {
        q8 = DELAY_MAX_SAMPLES << 8;
    }
    out->w[C_TIME_Q8] = q8;
    out->w[C_FEEDBACK] = dsp_q15(0.95f * ctl->knob[2]);
    out->w[C_DAMP_A] = dsp_onepole_coef(fx_tone_hz(ctl->knob[1]));
}

static void DSP_RAMFUNC(delay_apply)(void *state, const fx_coefs_t *c) {
    delay_t *d = (delay_t *)state;
    d->target_q8 = c->w[C_TIME_Q8];
    if (!d->primed) {
        d->time_q8 = d->target_q8;
        d->primed = 1;
    }
    d->feedback = c->w[C_FEEDBACK];
    d->damp_l.a = c->w[C_DAMP_A];
    d->damp_r.a = c->w[C_DAMP_A];
}

static void DSP_RAMFUNC(delay_process)(void *state, const int32_t *in_l, const int32_t *in_r, int32_t *out_l,
                                       int32_t *out_r, int n) {
    delay_t *d = (delay_t *)state;
    const int32_t fb = d->feedback;
    int32_t t = d->time_q8;
    const int32_t target = d->target_q8;
    for (int k = 0; k < n; k++) {
        int32_t step = (target - t) >> 11;  // glide, time constant 2048 samples
        if (step == 0 && t != target) {
            step = target > t ? 1 : -1;
        }
        t += step;
        uint32_t t_q16 = (uint32_t)t << 8;
        int32_t yl = dsp_delay_tap_q16(&d->l, t_q16);
        int32_t yr = dsp_delay_tap_q16(&d->r, t_q16);
        int32_t fl = mul_q15_loop(dsp_lp(&d->damp_l, yl), fb);
        int32_t fr = mul_q15_loop(dsp_lp(&d->damp_r, yr), fb);
        if (d->pingpong) {
            dsp_delay_write(&d->l, ((in_l[k] + in_r[k]) >> 1) + fr);
            dsp_delay_write(&d->r, fl);
        } else {
            dsp_delay_write(&d->l, in_l[k] + fl);
            dsp_delay_write(&d->r, in_r[k] + fr);
        }
        out_l[k] = yl;
        out_r[k] = yr;
    }
    d->time_q8 = t;
}

const fx_def_t fx_delay = {
    .name = "Delay",
    .display = "dLY",
    .variants = 2,
    .variant_name = {"Stereo", "Ping-pong"},
    .variant_display = {"StEr", "PinG"},
    .out_gain = {1.0f, 1.0f},
    .state_bytes = sizeof(delay_t),
    .init = delay_init,
    .derive = delay_derive,
    .apply = delay_apply,
    .process = delay_process,
};
