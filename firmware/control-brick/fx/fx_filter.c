// Control brick master effect: tempo-synced filter sweep.
//
// The wet is a resonant band-pass of the return whose centre sweeps with the beat; added to the dry
// (out = in + wet, ADR-005) it is a moving resonant peak over the music, an auto-wah / riser. A subtractive
// filter (removing the dry) is not possible: the dry passes analog, and the codec's 1-2 ms would turn a
// cancellation into a comb filter.
//
// Sweep length: the division x 8 beats at the tempo (1/4 -> 2 bars, 1/2 -> 4 bars, 1/8 -> 1 bar); FREE or no
// tempo: 4 s. The sweep is locked to the beat grid (it restarts on the grid, not on the click).
// Variant 0 SINE sweeps down and up around the centre, variant 1 RISE sweeps up over the whole length and jumps
// back (a build-up riser).
// Knobs: 1 LEVEL (engine), 2 CENTRE (200 Hz - 4 kHz), 3 RESONANCE (Q 0.7 - 12), 4 DEPTH (0 - 3 octaves).
//
// Core 1, RAM only. Single-precision floats on the M33's FPU (the DSP brick's effects are integer because the
// RP2040 has none); no library calls in the audio path: tan and exp2 are approximated inline.

#include <math.h>

#include "fx.h"
#include "transport.h"

#define FREE_SWEEP_S 4.0f
#define SWEEP_BEATS_PER_DIVISION 8.0f
#define FC_MIN 40.0f
#define FC_MAX (0.22f * DSP_FS)

enum {
    C_CENTRE = 0,  // float bits, Hz
    C_DEPTH,       // float bits, octaves
    C_K,           // float bits, 1 / Q
    C_SWEEP,       // sweep length in frames when synced; 0 = free
    C_SYNC_INC,    // 2^32 / C_SWEEP: grid position -> sweep phase without a 64-bit division on core 1
    C_FREE_INC,    // phase increment per frame when free (2^32 per sweep)
};

typedef struct {
    float s1[2], s2[2];  // integrator states, L / R
    float centre, depth, k;
    uint32_t sweep;
    uint32_t sync_inc;
    uint32_t free_inc;
    uint32_t free_phase;
    uint8_t rise;
} filter_t;

static int32_t float_bits(float f) {
    int32_t i;
    memcpy(&i, &f, sizeof(i));
    return i;
}

static inline float bits_float(int32_t i) {
    float f;
    memcpy(&f, &i, sizeof(f));
    return f;
}

static bool filter_init(void *state, dsp_arena_t *arena, uint8_t variant) {
    (void)arena;
    filter_t *f = (filter_t *)state;
    memset(f, 0, sizeof(*f));
    f->rise = variant == 1;
    f->centre = 800.0f;
    f->depth = 1.0f;
    f->k = 0.5f;
    f->free_inc = (uint32_t)(4294967296.0 / (FREE_SWEEP_S * DSP_FS));
    return true;
}

static void filter_derive(const fx_controls_t *ctl, fx_coefs_t *out) {
    memset(out, 0, sizeof(*out));
    float centre = 200.0f * powf(20.0f, ctl->knob[1]);  // 200 Hz .. 4 kHz
    float q = 0.7f * powf(12.0f / 0.7f, ctl->knob[2]);
    out->w[C_CENTRE] = float_bits(centre);
    out->w[C_DEPTH] = float_bits(3.0f * ctl->knob[3]);
    out->w[C_K] = float_bits(1.0f / q);
    if (ctl->division != 0 && ctl->division < fx_division_count && ctl->bpm >= 20.0f) {
        float beats = fx_divisions[ctl->division].beats * SWEEP_BEATS_PER_DIVISION;
        float frames = 60.0f / ctl->bpm * beats * DSP_FS;
        uint32_t len = frames < 1.0f ? 1u : (uint32_t)lrintf(frames);
        out->w[C_SWEEP] = (int32_t)len;
        out->w[C_SYNC_INC] = (int32_t)(uint32_t)(4294967296.0 / (double)len);
    }
    out->w[C_FREE_INC] = (int32_t)(uint32_t)(4294967296.0 / (FREE_SWEEP_S * DSP_FS));
}

static void DSP_RAMFUNC(filter_apply)(void *state, const fx_coefs_t *c) {
    filter_t *f = (filter_t *)state;
    f->centre = bits_float(c->w[C_CENTRE]);
    f->depth = bits_float(c->w[C_DEPTH]);
    f->k = bits_float(c->w[C_K]);
    f->sweep = (uint32_t)c->w[C_SWEEP];
    f->sync_inc = (uint32_t)c->w[C_SYNC_INC];
    f->free_inc = (uint32_t)c->w[C_FREE_INC];
}

// 2^x for |x| < 8, about 1e-4 relative error: exponent bits + a cubic for the fraction
static inline float fast_exp2(float x) {
    float fl = (float)(int32_t)x;
    if (fl > x) {
        fl -= 1.0f;
    }
    float fr = x - fl;
    float p = 1.0f + fr * (0.6951786f + fr * (0.2261527f + fr * 0.0782133f));
    int32_t bits;
    memcpy(&bits, &p, sizeof(bits));
    bits += (int32_t)fl << 23;
    memcpy(&p, &bits, sizeof(p));
    return p;
}

// tan(x) for 0 <= x <= 0.7 (fc up to 0.22 fs): Pade (3,2), under 0.1 % error there
static inline float fast_tan(float x) {
    float x2 = x * x;
    return x * (15.0f - x2) / (15.0f - 6.0f * x2);
}

// sweep position -1 .. 1 at frame (sine or rising saw)
static inline float sweep_value(const filter_t *f, uint32_t phase) {
    if (f->rise) {
        return (float)(int32_t)(phase - 0x80000000u) * (1.0f / 2147483648.0f);
    }
    return (float)dsp_sin(phase) * (1.0f / 32768.0f);
}

static void DSP_RAMFUNC(filter_process)(void *state, const int32_t *in_l, const int32_t *in_r, int32_t *out_l,
                                        int32_t *out_r, int n) {
    filter_t *f = (filter_t *)state;
    const transport_t *tp = &transport_block;

    // sweep phase at the middle of the block: synced to the beat grid, or free-running
    uint32_t phase;
    uint32_t mid = transport_block_frame + (uint32_t)(n / 2);
    if (f->sweep != 0 && tp->period_q8 != 0) {
        phase = transport_grid_pos(tp, mid, f->sweep) * f->sync_inc;
    } else {
        f->free_phase += f->free_inc * (uint32_t)n;
        phase = f->free_phase;
    }
    if (!f->rise) {
        phase -= 0x40000000u;  // start each sweep at the bottom of the sine
    }

    float fc = f->centre * fast_exp2(f->depth * sweep_value(f, phase));
    if (fc < FC_MIN) {
        fc = FC_MIN;
    }
    if (fc > FC_MAX) {
        fc = FC_MAX;
    }
    float g = fast_tan(3.14159265f * fc / (float)DSP_FS);
    float k = f->k;
    float a1 = 1.0f / (1.0f + g * (g + k));
    float a2 = g * a1;
    float a3 = g * a2;

    for (int c = 0; c < 2; c++) {
        const int32_t *in = c ? in_r : in_l;
        int32_t *out = c ? out_r : out_l;
        float s1 = f->s1[c];
        float s2 = f->s2[c];
        for (int i = 0; i < n; i++) {
            // topology-preserving state-variable filter (Zavalishin): stable under fast coefficient changes
            float x = (float)in[i];
            float v3 = x - s2;
            float v1 = a1 * s1 + a2 * v3;
            float v2 = s2 + a2 * s1 + a3 * v3;
            s1 = 2.0f * v1 - s1;
            s2 = 2.0f * v2 - s2;
            float y = k * v1;  // band-pass normalised to 0 dB at the peak
            if (y > 32767.0f) {
                y = 32767.0f;
            }
            if (y < -32768.0f) {
                y = -32768.0f;
            }
            out[i] = (int32_t)y;
        }
        // a denormal or a blow-up must never stick: reset the states if they leave the audio range
        if (!(s1 < 1.0e6f && s1 > -1.0e6f && s2 < 1.0e6f && s2 > -1.0e6f)) {
            s1 = 0.0f;
            s2 = 0.0f;
        }
        f->s1[c] = s1;
        f->s2[c] = s2;
    }
}

const fx_def_t fx_filter = {
    .name = "Filter sweep",
    .display = "FiLt",
    .variants = 2,
    .variant_name = {"Sine", "Rise"},
    .variant_display = {"SinE", "riSE"},
    .out_gain = {1.0f, 1.0f},
    .state_bytes = sizeof(filter_t),
    .init = filter_init,
    .derive = filter_derive,
    .apply = filter_apply,
    .process = filter_process,
};
