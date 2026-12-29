// DSP brick: fixed-point building blocks shared by every effect.
//
// Portable C99, no Pico SDK: the same code runs on the RP2040 (core 1) and in the host tests (test/).
// The RP2040 is a Cortex-M0+ without FPU or 64-bit multiply, so the audio path is integer only:
//
//   samples      int32 in Q14: 16384 = the codec's full scale. Delay lines store int16, which leaves 6 dB of
//                headroom inside reverb tanks and feedback loops before anything saturates.
//   coefficients Q15 (32768 = 1.0), |c| <= 1. mul_q15(x, c) needs |x| < 2^16, which clamp16() guarantees.
//   delays       samples, or Q16 (16.16) for modulated / fractional taps.
//
// Everything a running effect touches must live in RAM (see DSP_RAMFUNC): on the RP2040 core 0 erases flash
// sectors to save settings while core 1 keeps processing audio, so core 1 must never fetch code or constants
// from flash. Effects therefore copy their tables into their state structs at init.

#ifndef DSP_CORE_H
#define DSP_CORE_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define DSP_FS 48000
#define DSP_ONE 16384           // Q14 full scale
#define Q15_ONE 32768

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#if defined(DSP_TARGET_RP2040)
// placed in RAM by the SDK linker script (same section as __not_in_flash_func)
#define DSP_RAMFUNC(name) __attribute__((noinline, section(".time_critical." #name))) name
#define DSP_RAMDATA __attribute__((section(".data")))
#define DSP_DMB() __asm volatile("dmb" ::: "memory")
#else
#define DSP_RAMFUNC(name) name
#define DSP_RAMDATA
#define DSP_DMB() __sync_synchronize()
#endif

#define DSP_INLINE static inline __attribute__((always_inline))

DSP_INLINE int32_t clamp16(int32_t x) {
    if (x > 32767) {
        return 32767;
    }
    if (x < -32768) {
        return -32768;
    }
    return x;
}

// x * c, c in Q15, rounded to nearest. |x| < 2^16.
// Every shift in the audio path rounds: a plain >> rounds towards minus infinity, and inside a feedback loop
// with a gain near 1 that half-LSB bias builds up into a DC offset that never decays (seen in the hall at
// maximum decay before this was changed: a -48 dBFS residue).
DSP_INLINE int32_t mul_q15(int32_t x, int32_t c) {
    return (x * c + (1 << 14)) >> 15;
}

// x * c, c in Q15, truncated towards zero ("magnitude truncation"). For the loop gain of a feedback
// network: the result is never larger than the exact product, so a decaying loop cannot sustain a rounding limit
// cycle at the bottom of its tail.
DSP_INLINE int32_t mul_q15_tz(int32_t x, int32_t c) {
    int32_t p = x * c;
    return (p + ((p >> 31) & 0x7FFF)) >> 15;
}

// Gain inside a feedback loop (tank decay, FDN line gain, all-pass recursion). Rounded by default; build with
// -DDSP_LOOP_TRUNCATE to use magnitude truncation instead (kills limit cycles, but shortens quiet tails:
// test/analyse.py compares both).
#if defined(DSP_LOOP_TRUNCATE)
#define mul_q15_loop mul_q15_tz
#else
#define mul_q15_loop mul_q15
#endif

// ---------------------------------------------------------------- memory arena
// One static block shared by whichever effect is loaded (only one at a time). Allocation is a bump pointer;
// switching effect resets it.
typedef struct {
    int16_t *base;
    uint32_t size;  // int16 words
    uint32_t used;
} dsp_arena_t;

void dsp_arena_init(dsp_arena_t *arena, int16_t *base, uint32_t size_words);
void dsp_arena_reset(dsp_arena_t *arena);
// zeroed block of n int16 words, or NULL when the arena is full
int16_t *dsp_arena_take(dsp_arena_t *arena, uint32_t n);

// ---------------------------------------------------------------- delay line
// Circular int16 buffer of any length (no power-of-two rounding, to keep RAM for long delays).
// tap(n): the sample written n writes ago, 1 <= n <= size - 1 (same meaning as engine.js DelayLine.tap).
typedef struct {
    int16_t *buf;
    int32_t size;
    int32_t pos;  // next write index
} dsp_delay_t;

// max_delay = the longest tap that will be read (fractional taps read one sample further)
bool dsp_delay_init(dsp_delay_t *d, dsp_arena_t *arena, int32_t max_delay);

DSP_INLINE void dsp_delay_write(dsp_delay_t *d, int32_t x) {
    d->buf[d->pos] = (int16_t)clamp16(x);
    d->pos++;
    if (d->pos >= d->size) {
        d->pos = 0;
    }
}

DSP_INLINE int32_t dsp_delay_tap(const dsp_delay_t *d, int32_t n) {
    int32_t i = d->pos - n;
    if (i < 0) {
        i += d->size;
    }
    return d->buf[i];
}

// linear interpolation, delay in Q16 samples (>= 1.0)
DSP_INLINE int32_t dsp_delay_tap_q16(const dsp_delay_t *d, uint32_t delay_q16) {
    int32_t n = (int32_t)(delay_q16 >> 16);
    int32_t frac = (int32_t)((delay_q16 & 0xFFFFu) >> 1);  // Q15
    int32_t i = d->pos - n;
    if (i < 0) {
        i += d->size;
    }
    int32_t j = i - 1;
    if (j < 0) {
        j += d->size;
    }
    int32_t a = d->buf[i];
    int32_t b = d->buf[j];
    return a + (((b - a) * frac + (1 << 14)) >> 15);
}

// ---------------------------------------------------------------- Schroeder all-pass
// H = (z^-n - g) / (1 - g z^-n), as engine.js Allpass.
typedef struct {
    dsp_delay_t line;
    int32_t n;
    int32_t g;  // Q15
} dsp_allpass_t;

bool dsp_allpass_init(dsp_allpass_t *ap, dsp_arena_t *arena, int32_t n, float g, int32_t extra);

DSP_INLINE int32_t dsp_allpass_run_tap(dsp_allpass_t *ap, int32_t x, int32_t d) {
    int32_t w = clamp16(x + mul_q15_loop(d, ap->g));
    dsp_delay_write(&ap->line, w);
    return d - mul_q15(w, ap->g);
}

DSP_INLINE int32_t dsp_allpass(dsp_allpass_t *ap, int32_t x) {
    return dsp_allpass_run_tap(ap, x, dsp_delay_tap(&ap->line, ap->n));
}

// modulated all-pass: delay given in Q16
DSP_INLINE int32_t dsp_allpass_mod(dsp_allpass_t *ap, int32_t x, uint32_t delay_q16) {
    return dsp_allpass_run_tap(ap, x, dsp_delay_tap_q16(&ap->line, delay_q16));
}

// ---------------------------------------------------------------- one-pole filters
// y += a (x - y), with the state s = y << 14 and an exact update: e * a / 2^15 is split into a high and a low
// half so nothing overflows and nothing is lost (error under 2^-14 LSB). A plain (e >> 15) * a has a dead band
// of a whole LSB; inside a reverb tank or a DC blocker that leaves a stuck +-1 output for ever (seen in the
// plate's impulse response as a constant residue).
// Inputs in int16 range (|x| <= 2^15: delay-line outputs or clamp16()).
typedef struct {
    int32_t s;  // y << 14
    int32_t a;  // Q15, 0 <= a < 1
} dsp_onepole_t;

// a = 1 - exp(-2 pi fc / fs), fc limited to 0.45 fs (engine.js OnePole.setLowpass). Control rate only (float).
int32_t dsp_onepole_coef(float fc_hz);

DSP_INLINE int32_t dsp_lp(dsp_onepole_t *f, int32_t x) {
    int32_t e = (x << 14) - f->s;  // |e| <= 2^30
    int32_t eh = e >> 15;          // |eh| <= 2^15
    int32_t el = e & 0x7FFF;
    f->s += eh * f->a + ((el * f->a) >> 15);
    return (f->s + (1 << 13)) >> 14;
}

DSP_INLINE int32_t dsp_hp(dsp_onepole_t *f, int32_t x) {
    return x - dsp_lp(f, x);
}

// ---------------------------------------------------------------- sine LFO
// 256-point table in RAM, filled by dsp_tables_init() (call once at boot, before audio starts).
extern int16_t dsp_sine_table[257];
void dsp_tables_init(void);

// phase: full turn = 2^32. Returns Q15.
DSP_INLINE int32_t dsp_sin(uint32_t phase) {
    uint32_t i = phase >> 24;
    int32_t frac = (int32_t)((phase >> 9) & 0x7FFFu);
    int32_t a = dsp_sine_table[i];
    int32_t b = dsp_sine_table[i + 1];
    return a + (((b - a) * frac) >> 15);
}

// phase increment per sample for a frequency in Hz (control rate)
uint32_t dsp_lfo_inc(float hz);

// ---------------------------------------------------------------- conversions (control rate)
int32_t dsp_q15(float x);        // clamps to [-32768, 32767]
uint32_t dsp_q16(float samples); // samples -> Q16 delay

#endif
