// Control brick master effect: beat repeat.
//
// Engaged (FX ON), it waits for the next boundary of the beat grid, records one slice of the
// return and loops it on top of the music until disengaged; each pass can fade (DECAY). The dry keeps playing
// underneath (ADR-005: the wet is always added), so the repeat layers a stutter over the music rather than
// replacing it.
//
// Slice = the division at the tempo: 1/32 .. 1/2 (ICD-3 table), then 1, 2 and 4 bars (master_fx.h). It starts on
// the slice grid, or on the next bar for slices longer than a bar; bars count from the transport's phrase anchor.
// FREE or no tempo: TIME knob, 30 ms .. 4 s, starting at once. Variant 0 plays forwards, 1 backwards.
// Knobs: 1 LEVEL (engine), 2 TONE (low-pass of the repeats), 3 DECAY (0 = every pass at full level, 1 = each
// pass 6 dB down), 4 TIME (FREE only).
//
// Memory: the PSRAM (bigmem, 4 MB region: 21.8 s of stereo; slices up to 20 s, longer ones are halved). Without
// PSRAM: two 0.9 s SRAM buffers from the engine's arena, as before (bars halved until they fit, FREE to 0.9 s).
//
// Core 1, RAM only (DSP_RAMFUNC), integer path in Q14 like the DSP brick's effects.

#include <math.h>

#include "bigmem.h"
#include "fx.h"
#include "master_fx.h"
#include "transport.h"

#define REPEAT_SRAM_MAX_S 0.9f  // no PSRAM: the arena
#define REPEAT_LONG_MAX_S 20.0f  // PSRAM: 4 bars down to 48 BPM
#define REPEAT_FREE_LONG_S 4.0f  // FREE with PSRAM: TIME knob to 4 s
#define REPEAT_MIN_S 0.03f
#define EDGE_FRAMES 64  // 1.3 ms fade at the slice edges: no clicks at the loop point
#define RELEASE_FRAMES 256

enum {
    C_SLICE = 0,  // frames
    C_DECAY,      // Q15 gain per pass
    C_TONE_A,     // Q15
    C_SYNCED,     // 1 = start on the beat grid
};

enum {
    MODE_IDLE = 0,
    MODE_ARMED,
    MODE_RECORD,
    MODE_LOOP,
    MODE_RELEASE,
};

typedef struct {
    volatile uint32_t *mem;  // PSRAM (uncached), one packed stereo frame per word; NULL: the SRAM buffers
    int16_t *buf_l, *buf_r;
    int32_t slice;       // frames in the running slice
    int32_t next_slice;  // from the coefficients, taken at the next start
    int32_t quantum;     // grid the start waits for: the slice, at most a bar
    uint32_t grid_last;  // grid position of the previous frame while armed
    int32_t pos;
    int32_t gain;        // Q15, this pass
    int32_t decay;       // Q15
    int32_t release;     // frames left of the release fade
    uint8_t mode;
    uint8_t reverse;
    uint8_t synced;
    dsp_onepole_t tone_l, tone_r;
} repeat_t;

// core 0: init and derive agree on the longest slice through these
static int32_t max_frames(void) {
    uint32_t mem = bigmem_frames(BIGMEM_REPEAT);
    if (mem == 0) {
        return (int32_t)(REPEAT_SRAM_MAX_S * DSP_FS);
    }
    uint32_t want = (uint32_t)(REPEAT_LONG_MAX_S * DSP_FS);
    return (int32_t)(mem < want ? mem : want);
}

static float free_max_s(void) {
    return bigmem_frames(BIGMEM_REPEAT) ? REPEAT_FREE_LONG_S : REPEAT_SRAM_MAX_S;
}

static bool repeat_init(void *state, dsp_arena_t *arena, uint8_t variant) {
    repeat_t *r = (repeat_t *)state;
    memset(r, 0, sizeof(*r));
    r->reverse = variant == 1;
    r->mem = bigmem_region(BIGMEM_REPEAT);
    if (!r->mem) {
        r->buf_l = dsp_arena_take(arena, (uint32_t)max_frames());
        r->buf_r = dsp_arena_take(arena, (uint32_t)max_frames());
        if (!r->buf_l || !r->buf_r) {
            return false;
        }
    }
    r->next_slice = (int32_t)(0.25f * DSP_FS);
    r->slice = r->next_slice;
    r->decay = Q15_ONE - 1;
    r->tone_l.a = Q15_ONE - 1;
    r->tone_r.a = Q15_ONE - 1;
    return true;
}

static void repeat_derive(const fx_controls_t *ctl, fx_coefs_t *out) {
    memset(out, 0, sizeof(*out));
    int32_t longest = max_frames();
    float max_s = (float)longest / DSP_FS;
    float free_hi = free_max_s();
    float s = REPEAT_MIN_S * powf(free_hi / REPEAT_MIN_S, ctl->knob[3]);
    float beats = master_division_beats(ctl->division);
    bool synced = ctl->division != 0 && beats > 0.0f && ctl->bpm >= 20.0f;
    if (synced) {
        s = 60.0f / ctl->bpm * beats;
        while (s > max_s) {
            s *= 0.5f;  // keeps the rhythm
        }
    }
    int32_t frames = (int32_t)lrintf(s * DSP_FS);
    if (frames < 2 * EDGE_FRAMES) {
        frames = 2 * EDGE_FRAMES;
    }
    if (frames > longest) {
        frames = longest;
    }
    out->w[C_SLICE] = frames;
    out->w[C_DECAY] = dsp_q15(powf(10.0f, -6.0f * ctl->knob[2] / 20.0f) - 1.0f / 32768.0f);
    out->w[C_TONE_A] = dsp_onepole_coef(fx_tone_hz(ctl->knob[1]));
    out->w[C_SYNCED] = synced ? 1 : 0;
}

static void DSP_RAMFUNC(repeat_apply)(void *state, const fx_coefs_t *c) {
    repeat_t *r = (repeat_t *)state;
    r->next_slice = c->w[C_SLICE];
    r->decay = c->w[C_DECAY];
    r->tone_l.a = c->w[C_TONE_A];
    r->tone_r.a = c->w[C_TONE_A];
    r->synced = (uint8_t)c->w[C_SYNCED];
}

static inline int32_t edge_gain(int32_t pos, int32_t slice) {
    int32_t e = pos < slice - 1 - pos ? pos : slice - 1 - pos;  // frames to the nearer edge
    return e >= EDGE_FRAMES ? Q15_ONE : (e * Q15_ONE) / EDGE_FRAMES;
}

DSP_INLINE void put_frame(repeat_t *r, int32_t i, int32_t l, int32_t rr) {
    if (r->mem) {
        if (bigmem_block_ok) {
            r->mem[i] = bigmem_pack(l, rr);
        }
    } else {
        r->buf_l[i] = (int16_t)l;
        r->buf_r[i] = (int16_t)rr;
    }
}

DSP_INLINE void get_frame(const repeat_t *r, int32_t i, int32_t *l, int32_t *rr) {
    if (r->mem) {
        uint32_t w = bigmem_block_ok ? r->mem[i] : 0u;  // held for a flash write: silence
        *l = (int16_t)(w >> 16);
        *rr = (int16_t)(w & 0xFFFFu);
    } else {
        *l = r->buf_l[i];
        *rr = r->buf_r[i];
    }
}

static void DSP_RAMFUNC(repeat_process)(void *state, const int32_t *in_l, const int32_t *in_r, int32_t *out_l,
                                        int32_t *out_r, int n) {
    repeat_t *r = (repeat_t *)state;
    const transport_t *tp = &transport_block;
    bool engaged = tp->engaged != 0;
    uint32_t frame = transport_block_frame;

    for (int k = 0; k < n; k++, frame++) {
        int32_t yl = 0;
        int32_t yr = 0;
        if (r->mode == MODE_IDLE && engaged) {
            r->slice = r->next_slice;
            if (r->synced && tp->period_q8 != 0) {
                int32_t bar = (int32_t)(((uint64_t)tp->period_q8 * MASTER_BAR_BEATS) >> 8);
                r->quantum = (r->slice < bar || bar <= 0) ? r->slice : bar;
                r->grid_last = UINT32_MAX;
                r->mode = MODE_ARMED;
            } else {
                r->mode = MODE_RECORD;
                r->pos = 0;
            }
        }
        if (r->mode == MODE_ARMED) {
            if (!engaged) {
                r->mode = MODE_IDLE;
            } else {
                bool first = r->grid_last == UINT32_MAX;
                uint32_t g = transport_grid_pos(tp, frame, (uint32_t)r->quantum);
                if (transport_grid_wrapped(g, (uint32_t)r->quantum, &r->grid_last) || (first && g == 0)) {
                    r->mode = MODE_RECORD;
                    r->pos = 0;
                }
            }
        }
        if (r->mode == MODE_RECORD) {
            if (!engaged) {
                r->mode = MODE_IDLE;
            } else {
                put_frame(r, r->pos, clamp16(in_l[k]), clamp16(in_r[k]));
                if (++r->pos >= r->slice) {
                    r->pos = 0;
                    r->gain = Q15_ONE - 1;
                    r->mode = MODE_LOOP;
                }
            }
        } else if (r->mode == MODE_LOOP || r->mode == MODE_RELEASE) {
            if (r->mode == MODE_LOOP && !engaged) {
                r->mode = MODE_RELEASE;
                r->release = RELEASE_FRAMES;
            }
            int32_t i = r->reverse ? r->slice - 1 - r->pos : r->pos;
            int32_t g = mul_q15(r->gain, edge_gain(r->pos, r->slice));
            if (r->mode == MODE_RELEASE) {
                g = (g * r->release) / RELEASE_FRAMES;
                if (--r->release <= 0) {
                    r->mode = MODE_IDLE;
                }
            }
            int32_t sl, sr;
            get_frame(r, i, &sl, &sr);
            yl = mul_q15(sl, g);
            yr = mul_q15(sr, g);
            if (++r->pos >= r->slice) {
                r->pos = 0;
                r->gain = mul_q15(r->gain, r->decay);
            }
        }
        out_l[k] = dsp_lp(&r->tone_l, yl);
        out_r[k] = dsp_lp(&r->tone_r, yr);
    }
    // core 0 holds its settings save while this is set (bigmem.h)
    bigmem_set_busy(r->mem != 0 && r->mode != MODE_IDLE);
}

const fx_def_t fx_repeat = {
    .name = "Beat repeat",
    .display = "rPt",
    .variants = 2,
    .variant_name = {"Forward", "Reverse"},
    .variant_display = {"Fd", "rEV"},
    .out_gain = {1.0f, 1.0f},
    .state_bytes = sizeof(repeat_t),
    .init = repeat_init,
    .derive = repeat_derive,
    .apply = repeat_apply,
    .process = repeat_process,
};
