// DSP brick: fixed-point building blocks (control-rate helpers; the per-sample parts are inline in dsp_core.h).

#include "dsp_core.h"

#include <math.h>

int16_t dsp_sine_table[257] DSP_RAMDATA;

void dsp_tables_init(void) {
    for (int i = 0; i <= 256; i++) {
        double v = sin(2.0 * M_PI * (double)i / 256.0);
        dsp_sine_table[i] = (int16_t)lrint(v * 32767.0);
    }
}

uint32_t dsp_lfo_inc(float hz) {
    return (uint32_t)((double)hz / DSP_FS * 4294967296.0);
}

int32_t dsp_q15(float x) {
    long v = lrintf(x * 32768.0f);
    if (v > 32767) {
        v = 32767;
    }
    if (v < -32768) {
        v = -32768;
    }
    return (int32_t)v;
}

uint32_t dsp_q16(float samples) {
    if (samples < 1.0f) {
        samples = 1.0f;
    }
    return (uint32_t)lrintf(samples * 65536.0f);
}

int32_t dsp_onepole_coef(float fc_hz) {
    float limit = 0.45f * DSP_FS;
    if (fc_hz > limit) {
        fc_hz = limit;
    }
    return dsp_q15(1.0f - expf(-2.0f * (float)M_PI * fc_hz / DSP_FS));
}

void dsp_arena_init(dsp_arena_t *arena, int16_t *base, uint32_t size_words) {
    arena->base = base;
    arena->size = size_words;
    arena->used = 0;
}

void dsp_arena_reset(dsp_arena_t *arena) {
    arena->used = 0;
}

int16_t *dsp_arena_take(dsp_arena_t *arena, uint32_t n) {
    n = (n + 1u) & ~1u;  // keep 32-bit alignment
    if (arena->used + n > arena->size) {
        return NULL;
    }
    int16_t *p = arena->base + arena->used;
    arena->used += n;
    memset(p, 0, n * sizeof(int16_t));
    return p;
}

bool dsp_delay_init(dsp_delay_t *d, dsp_arena_t *arena, int32_t max_delay) {
    d->size = max_delay + 2;
    d->pos = 0;
    d->buf = dsp_arena_take(arena, (uint32_t)d->size);
    return d->buf != NULL;
}

bool dsp_allpass_init(dsp_allpass_t *ap, dsp_arena_t *arena, int32_t n, float g, int32_t extra) {
    ap->n = n;
    ap->g = dsp_q15(g);
    return dsp_delay_init(&ap->line, arena, n + extra + 1);
}
