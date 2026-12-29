// DSP brick effect 1: reverb. Variant 0 = plate (Dattorro), variant 1 = hall (8-line FDN).
//
// Fixed-point port of kicad/reverb/simulation/engine/engine.js (the listening test of 16 Dec 2026). Same delay
// lengths, gains, modulation and output taps; differences, all small:
//   - 16-bit delay lines at Q14 (engine.js used float); 6 dB headroom inside the tanks
//   - the hall's 19 kHz output biquad is left out (the TONE low-pass and the codec's DAC filter follow it)
// test/ compares the impulse responses and T60 with the JS engine.
//
// Knobs: 1 LEVEL (engine), 2 TONE (wet low-pass 1.5-16 kHz), 3 DECAY, 4 PRE-DELAY (0-250 ms) when the
// division is FREE or no tempo is known; otherwise the pre-delay follows the tempo and the DIV- / DIV+ division.

#include <math.h>

#include "fx.h"

#define MAX_PREDELAY_S 0.6f
#define MAX_PREDELAY_SAMPLES ((int32_t)(MAX_PREDELAY_S * DSP_FS))
#define FREE_PREDELAY_MAX_S 0.25f

// coefficient block layout (shared by both variants)
enum {
    C_TONE_A = 0,  // Q15 one-pole coefficient
    C_PREDELAY,    // samples
    C_DECAY,       // plate: tank gain Q15
    C_HALL_GAIN0,  // hall: 8 line gains Q15
};

// ================================================================ plate (Dattorro 1997)
typedef struct {
    dsp_delay_t pre;
    dsp_onepole_t input_hp, bandwidth, damp_l, damp_r, tone_l, tone_r;
    dsp_allpass_t diff[4];
    dsp_allpass_t ap_l1, ap_l2, ap_r1, ap_r2;
    dsp_delay_t d_l1, d_l2, d_r1, d_r2;
    int32_t n_l1, n_l2, n_r1, n_r2;
    uint32_t ap_l1_q16, ap_r1_q16;  // centre delay of the modulated all-passes
    int32_t excursion_q8;           // modulation depth, Q8 samples
    int32_t tap_l[7], tap_r[7];     // output taps (left: dR1, dR1, apR2, dR2, dL1, apL2, dL2)
    uint32_t lfo, lfo_inc;
    int32_t pre_samples;
    int32_t decay;
} plate_t;

static int32_t plate_scale(int32_t n) {
    return (int32_t)lrint(n * (double)DSP_FS / 29761.0);
}

static bool plate_init(plate_t *p, dsp_arena_t *a) {
    static const int32_t diff_n[4] = {142, 107, 379, 277};
    static const float diff_g[4] = {0.75f, 0.75f, 0.625f, 0.625f};
    static const int32_t tl[7] = {266, 2974, 1913, 1996, 1990, 187, 1066};
    static const int32_t tr[7] = {353, 3627, 1228, 2673, 2111, 335, 121};
    bool ok = true;
    float excursion = 16.0f * DSP_FS / 29761.0f;
    int32_t ext = (int32_t)ceilf(excursion) + 2;

    memset(p, 0, sizeof(*p));
    ok = ok && dsp_delay_init(&p->pre, a, MAX_PREDELAY_SAMPLES + 2);
    for (int i = 0; i < 4; i++) {
        ok = ok && dsp_allpass_init(&p->diff[i], a, plate_scale(diff_n[i]), diff_g[i], 0);
    }
    ok = ok && dsp_allpass_init(&p->ap_l1, a, plate_scale(672), -0.7f, ext);
    ok = ok && dsp_allpass_init(&p->ap_r1, a, plate_scale(908), -0.7f, ext);
    ok = ok && dsp_allpass_init(&p->ap_l2, a, plate_scale(1800), 0.5f, 0);
    ok = ok && dsp_allpass_init(&p->ap_r2, a, plate_scale(2656), 0.5f, 0);
    p->n_l1 = plate_scale(4453);
    p->n_l2 = plate_scale(3720);
    p->n_r1 = plate_scale(4217);
    p->n_r2 = plate_scale(3163);
    ok = ok && dsp_delay_init(&p->d_l1, a, p->n_l1);
    ok = ok && dsp_delay_init(&p->d_l2, a, p->n_l2);
    ok = ok && dsp_delay_init(&p->d_r1, a, p->n_r1);
    ok = ok && dsp_delay_init(&p->d_r2, a, p->n_r2);
    if (!ok) {
        return false;
    }
    p->ap_l1_q16 = (uint32_t)p->ap_l1.n << 16;
    p->ap_r1_q16 = (uint32_t)p->ap_r1.n << 16;
    p->excursion_q8 = (int32_t)lrintf(excursion * 256.0f);
    for (int i = 0; i < 7; i++) {
        p->tap_l[i] = plate_scale(tl[i]);
        p->tap_r[i] = plate_scale(tr[i]);
    }
    p->input_hp.a = dsp_onepole_coef(30.0f);
    p->bandwidth.a = dsp_onepole_coef(9500.0f);
    p->damp_l.a = dsp_onepole_coef(6000.0f);
    p->damp_r.a = p->damp_l.a;
    p->tone_l.a = Q15_ONE - 1;
    p->tone_r.a = p->tone_l.a;
    p->lfo_inc = dsp_lfo_inc(1.0f);
    p->pre_samples = 1;
    p->decay = dsp_q15(0.6f);
    return true;
}

static void DSP_RAMFUNC(plate_process)(plate_t *p, const int32_t *in_l, const int32_t *in_r, int32_t *out_l,
                                       int32_t *out_r, int n) {
    const int32_t decay = p->decay;
    // 1 Hz LFO, updated once per block (moves the read position by under 0.1 sample per block)
    p->lfo += p->lfo_inc * (uint32_t)n;
    const int32_t mod_q16 = (dsp_sin(p->lfo) * p->excursion_q8) >> 7;  // Q15 * Q8 -> Q16
    const uint32_t read_l1 = (uint32_t)((int32_t)p->ap_l1_q16 + mod_q16);
    const uint32_t read_r1 = (uint32_t)((int32_t)p->ap_r1_q16 - mod_q16);
    for (int k = 0; k < n; k++) {
        int32_t send = (in_l[k] + in_r[k]) >> 1;
        dsp_delay_write(&p->pre, dsp_hp(&p->input_hp, send));
        int32_t v = dsp_lp(&p->bandwidth, dsp_delay_tap(&p->pre, p->pre_samples));
        v = dsp_allpass(&p->diff[0], v);
        v = dsp_allpass(&p->diff[1], v);
        v = dsp_allpass(&p->diff[2], v);
        v = dsp_allpass(&p->diff[3], v);

        int32_t from_r = mul_q15_loop(dsp_delay_tap(&p->d_r2, p->n_r2), decay);
        int32_t from_l = mul_q15_loop(dsp_delay_tap(&p->d_l2, p->n_l2), decay);

        // left half of the tank
        int32_t l = dsp_allpass_mod(&p->ap_l1, v + from_r, read_l1);
        dsp_delay_write(&p->d_l1, l);
        l = mul_q15_loop(dsp_lp(&p->damp_l, dsp_delay_tap(&p->d_l1, p->n_l1)), decay);
        l = dsp_allpass(&p->ap_l2, l);
        dsp_delay_write(&p->d_l2, l);

        // right half
        int32_t r = dsp_allpass_mod(&p->ap_r1, v + from_l, read_r1);
        dsp_delay_write(&p->d_r1, r);
        r = mul_q15_loop(dsp_lp(&p->damp_r, dsp_delay_tap(&p->d_r1, p->n_r1)), decay);
        r = dsp_allpass(&p->ap_r2, r);
        dsp_delay_write(&p->d_r2, r);

        // Dattorro's output taps, x 0.6
        int32_t yl = dsp_delay_tap(&p->d_r1, p->tap_l[0]) + dsp_delay_tap(&p->d_r1, p->tap_l[1])
                     - dsp_delay_tap(&p->ap_r2.line, p->tap_l[2]) + dsp_delay_tap(&p->d_r2, p->tap_l[3])
                     - dsp_delay_tap(&p->d_l1, p->tap_l[4]) - dsp_delay_tap(&p->ap_l2.line, p->tap_l[5])
                     - dsp_delay_tap(&p->d_l2, p->tap_l[6]);
        int32_t yr = dsp_delay_tap(&p->d_l1, p->tap_r[0]) + dsp_delay_tap(&p->d_l1, p->tap_r[1])
                     - dsp_delay_tap(&p->ap_l2.line, p->tap_r[2]) + dsp_delay_tap(&p->d_l2, p->tap_r[3])
                     - dsp_delay_tap(&p->d_r1, p->tap_r[4]) - dsp_delay_tap(&p->ap_r2.line, p->tap_r[5])
                     - dsp_delay_tap(&p->d_r2, p->tap_r[6]);
        yl = clamp16((yl * 4915 + (1 << 12)) >> 13);  // 0.6 in Q13; |y| < 7 * 2^15, product < 2^31
        yr = clamp16((yr * 4915 + (1 << 12)) >> 13);
        out_l[k] = dsp_lp(&p->tone_l, yl);
        out_r[k] = dsp_lp(&p->tone_r, yr);
    }
}

// ================================================================ hall (8-line modulated FDN)
#define HALL_LINES 8
#define HALL_EARLY 9

typedef struct {
    dsp_delay_t pre, early;
    dsp_delay_t line[HALL_LINES];
    dsp_onepole_t damp[HALL_LINES];
    dsp_allpass_t diff[4];
    dsp_onepole_t input_hp, tone_l, tone_r;
    uint32_t len_q16[HALL_LINES];
    int32_t mod_depth_q11;  // modulation depth, Q11 samples (keeps depth * sin inside 32 bits)
    uint32_t mod_phase[HALL_LINES], mod_inc[HALL_LINES];
    uint32_t read_q16[HALL_LINES];  // modulated read position, updated once per block
    int32_t gain[HALL_LINES];  // Q15
    int32_t early_n[HALL_EARLY];  // whole samples: the early taps are not modulated
    int32_t early_gl[HALL_EARLY], early_gr[HALL_EARLY];  // Q15
    int32_t pre_samples;
} hall_t;

static const float hall_len_ms[HALL_LINES] = {29.1f, 34.7f, 40.3f, 45.9f, 51.1f, 57.7f, 63.1f, 69.7f};

static int32_t hall_len(int i) {
    return (int32_t)lrintf(hall_len_ms[i] * 0.001f * DSP_FS);
}

static bool hall_init(hall_t *h, dsp_arena_t *a) {
    static const float diff_ms[4] = {5.3f, 3.7f, 2.3f, 1.3f};
    static const float mod_hz[HALL_LINES] = {0.31f, 0.37f, 0.43f, 0.47f, 0.53f, 0.59f, 0.61f, 0.67f};
    static const float early[HALL_EARLY][3] = {
        {7.1f, 0.62f, 0.3f},  {11.3f, -0.5f, 0.7f},  {17.9f, 0.42f, -0.4f},
        {23.3f, -0.36f, 0.55f}, {31.7f, 0.3f, -0.6f}, {41.1f, -0.25f, 0.2f},
        {53.9f, 0.2f, -0.3f}, {67.3f, -0.16f, 0.45f}, {79.1f, 0.12f, -0.2f},
    };
    bool ok = true;
    float depth = 0.35e-3f * DSP_FS;

    memset(h, 0, sizeof(*h));
    ok = ok && dsp_delay_init(&h->pre, a, MAX_PREDELAY_SAMPLES + 2);
    ok = ok && dsp_delay_init(&h->early, a, (int32_t)(0.09f * DSP_FS) + 2);
    for (int i = 0; i < HALL_LINES; i++) {
        int32_t n = hall_len(i);
        ok = ok && dsp_delay_init(&h->line[i], a, n + 2);
        h->len_q16[i] = (uint32_t)n << 16;
        h->damp[i].a = dsp_onepole_coef(12000.0f);
        h->mod_phase[i] = (uint32_t)((double)i * 0.7853 / (2.0 * M_PI) * 4294967296.0);
        h->mod_inc[i] = dsp_lfo_inc(mod_hz[i]);
    }
    for (int i = 0; i < 4; i++) {
        ok = ok && dsp_allpass_init(&h->diff[i], a, (int32_t)lrintf(diff_ms[i] * 0.001f * DSP_FS), 0.6f, 0);
    }
    if (!ok) {
        return false;
    }
    h->mod_depth_q11 = (int32_t)lrintf(depth * 2048.0f);
    for (int i = 0; i < HALL_EARLY; i++) {
        float g = early[i][1] * 0.3f;
        float pan = early[i][2];
        h->early_n[i] = (int32_t)lrintf(early[i][0] * 0.001f * DSP_FS);
        h->early_gl[i] = dsp_q15(g * (1.0f - pan) * 0.5f);
        h->early_gr[i] = dsp_q15(g * (1.0f + pan) * 0.5f);
    }
    h->input_hp.a = dsp_onepole_coef(30.0f);
    h->tone_l.a = Q15_ONE - 1;
    h->tone_r.a = h->tone_l.a;
    h->pre_samples = 1;
    for (int i = 0; i < HALL_LINES; i++) {
        h->gain[i] = dsp_q15(powf(10.0f, -3.0f * (float)hall_len(i) / (2.5f * DSP_FS)));
    }
    return true;
}

static void DSP_RAMFUNC(hall_process)(hall_t *h, const int32_t *in_l, const int32_t *in_r, int32_t *out_l,
                                      int32_t *out_r, int n) {
    int32_t v[HALL_LINES];
    // modulation once per block: at 0.31-0.67 Hz and 17 samples of depth a read position moves under 0.05
    // samples per 32-sample block, so per-sample updates would cost 8 sine lookups a sample for nothing audible
    for (int i = 0; i < HALL_LINES; i++) {
        h->mod_phase[i] += h->mod_inc[i] * (uint32_t)n;
        // depth * (1 + sin): Q11 * Q15 >> 10 -> Q16
        int32_t m = h->mod_depth_q11 * 32 + ((h->mod_depth_q11 * dsp_sin(h->mod_phase[i])) >> 10);
        h->read_q16[i] = h->len_q16[i] - (uint32_t)m;
    }
    for (int k = 0; k < n; k++) {
        int32_t send = (in_l[k] + in_r[k]) >> 1;
        dsp_delay_write(&h->pre, dsp_hp(&h->input_hp, send));
        int32_t s = dsp_delay_tap(&h->pre, h->pre_samples);

        dsp_delay_write(&h->early, s);
        int32_t early_l = 0;
        int32_t early_r = 0;
        for (int i = 0; i < HALL_EARLY; i++) {
            int32_t e = dsp_delay_tap(&h->early, h->early_n[i]);
            early_l += mul_q15(e, h->early_gl[i]);
            early_r += mul_q15(e, h->early_gr[i]);
        }

        int32_t d = s;
        for (int i = 0; i < 4; i++) {
            d = dsp_allpass(&h->diff[i], d);
        }

        for (int i = 0; i < HALL_LINES; i++) {
            int32_t read = dsp_delay_tap_q16(&h->line[i], h->read_q16[i]);
            v[i] = mul_q15_loop(dsp_lp(&h->damp[i], read), h->gain[i]);
        }

        int32_t wet_l = v[0] - v[1] + v[2] - v[3] + v[4] + v[5] - v[6] - v[7];
        int32_t wet_r = v[0] + v[1] - v[2] - v[3] + v[4] - v[5] - v[6] + v[7];

        // orthonormal fast Walsh-Hadamard transform (butterflies, then 1 / sqrt(8))
        for (int step = 1; step < HALL_LINES; step <<= 1) {
            for (int i = 0; i < HALL_LINES; i += step << 1) {
                for (int j = i; j < i + step; j++) {
                    int32_t x = v[j];
                    int32_t y = v[j + step];
                    v[j] = x + y;
                    v[j + step] = x - y;
                }
            }
        }
        int32_t half_d = d >> 1;
        for (int i = 0; i < HALL_LINES; i++) {
            int32_t fb = (v[i] * 5793 + (1 << 13)) >> 14;  // 1/sqrt(8) in Q14, rounded; |v| < 2^18
            dsp_delay_write(&h->line[i], fb + ((i & 1) ? -half_d : half_d));
        }

        // wet x 0.35 (Q14 5734; |wet| < 2^18) + early reflections
        int32_t yl = clamp16(((wet_l * 5734 + (1 << 13)) >> 14) + early_l);
        int32_t yr = clamp16(((wet_r * 5734 + (1 << 13)) >> 14) + early_r);
        out_l[k] = dsp_lp(&h->tone_l, yl);
        out_r[k] = dsp_lp(&h->tone_r, yr);
    }
}

// ================================================================ the effect
typedef struct {
    uint8_t variant;
    union {
        plate_t plate;
        hall_t hall;
    } u;
} reverb_t;

static bool reverb_init(void *state, dsp_arena_t *arena, uint8_t variant) {
    reverb_t *r = (reverb_t *)state;
    r->variant = variant;
    if (variant == 0) {
        return plate_init(&r->u.plate, arena);
    }
    return hall_init(&r->u.hall, arena);
}

// decay knob -> plate tank gain 0.2 .. 0.97, hall T60 0.8 .. 8 s (engine.js)
static void reverb_derive(const fx_controls_t *ctl, fx_coefs_t *out) {
    memset(out, 0, sizeof(*out));
    out->w[C_TONE_A] = dsp_onepole_coef(fx_tone_hz(ctl->knob[1]));

    float k4 = ctl->knob[3];
    float free_s = FREE_PREDELAY_MAX_S * k4 * k4;  // square law: fine steps at short pre-delays
    float pre_s = fx_division_seconds(ctl, free_s, MAX_PREDELAY_S);
    int32_t pre = (int32_t)lrintf(pre_s * DSP_FS);
    if (pre < 1) {
        pre = 1;
    }
    if (pre > MAX_PREDELAY_SAMPLES) {
        pre = MAX_PREDELAY_SAMPLES;
    }
    out->w[C_PREDELAY] = pre;

    float decay = ctl->knob[2];
    if (ctl->variant == 0) {
        out->w[C_DECAY] = dsp_q15(0.2f + 0.77f * decay);
    } else {
        float t60 = 0.8f * powf(10.0f, decay);
        for (int i = 0; i < HALL_LINES; i++) {
            out->w[C_HALL_GAIN0 + i] = dsp_q15(powf(10.0f, -3.0f * (float)hall_len(i) / (t60 * DSP_FS)));
        }
    }
}

static void DSP_RAMFUNC(reverb_apply)(void *state, const fx_coefs_t *c) {
    reverb_t *r = (reverb_t *)state;
    if (r->variant == 0) {
        plate_t *p = &r->u.plate;
        p->tone_l.a = c->w[C_TONE_A];
        p->tone_r.a = c->w[C_TONE_A];
        p->pre_samples = c->w[C_PREDELAY];
        p->decay = c->w[C_DECAY];
    } else {
        hall_t *h = &r->u.hall;
        h->tone_l.a = c->w[C_TONE_A];
        h->tone_r.a = c->w[C_TONE_A];
        h->pre_samples = c->w[C_PREDELAY];
        for (int i = 0; i < HALL_LINES; i++) {
            h->gain[i] = c->w[C_HALL_GAIN0 + i];
        }
    }
}

static void DSP_RAMFUNC(reverb_process)(void *state, const int32_t *in_l, const int32_t *in_r, int32_t *out_l,
                                        int32_t *out_r, int n) {
    reverb_t *r = (reverb_t *)state;
    if (r->variant == 0) {
        plate_process(&r->u.plate, in_l, in_r, out_l, out_r, n);
    } else {
        hall_process(&r->u.hall, in_l, in_r, out_l, out_r, n);
    }
}

const fx_def_t fx_reverb = {
    .name = "Reverb",
    .display = "rEv",
    .variants = 2,
    .variant_name = {"Plate", "Hall"},
    .variant_display = {"PLAt", "HALL"},
    .out_gain = {0.95049f, 1.3888f},  // kicad/reverb/simulation/engine/calibration.json
    .state_bytes = sizeof(reverb_t),
    .init = reverb_init,
    .derive = reverb_derive,
    .apply = reverb_apply,
    .process = reverb_process,
};
