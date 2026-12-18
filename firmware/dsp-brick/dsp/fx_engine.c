// DSP brick: the wet path around the effects.
//
//   codec ADC (L, R) -> Q14 -> effect -> wet L / R x LEVEL -> codec DAC
//
// The analog board around the codec (docs/stack-interface.md 6): the ADC sees -0.40 x the input (stage 1 inverts)
// and the output is in - 2.2 x DAC (stage 2 inverts the wet). The two inversions cancel, so the firmware adds
// the wet in phase without flipping any sign, and the wet reaches the output at 0.40 x 2.2 = 0.88 of the
// listening test's level. ANALOG_WET_TRIM puts that back so LEVEL behaves as in the listening test.
//
// Two cores: core 1 runs fx_engine_process() from the audio DMA interrupt; core 0 loads effects and publishes
// coefficients. They share:
//   - a seqlock'd coefficient block (core 0 writes, core 1 copies at the start of a block)
//   - mute_request / engine_state for the fade out / load / fade in sequence
//   - a spinlock held by core 1 while it runs the effect and by core 0 while it loads one, so an effect
//     is never initialised under a running process(), even if the fade could not complete.

#include <math.h>

#include "fx.h"

#if defined(DSP_TARGET_RP2040)
#include "hardware/sync.h"
#endif

#define ANALOG_WET_TRIM (1.0f / 0.88f)
#define LEVEL_SMOOTH_A 66  // Q15 of 0.002 per sample: 10 ms, as engine.js
#define STATE_BYTES 2048
#define LOAD_WAIT_STEPS 300

typedef struct {
    fx_coefs_t coefs;
    int32_t level_q12;  // LEVEL x output normalisation x trim, Q12
} fx_published_t;

// ---- shared
static fx_published_t published;
static volatile uint32_t published_seq;
static volatile uint32_t mute_request;
static volatile uint32_t engine_state = FX_ENGINE_MUTED;

// ---- owned by core 1 while running (core 0 touches them only under the lock)
static dsp_arena_t arena;
static uint32_t state_mem[STATE_BYTES / 4];
static void (*run_apply)(void *state, const fx_coefs_t *coefs);
static void (*run_process)(void *state, const int32_t *in_l, const int32_t *in_r, int32_t *out_l, int32_t *out_r,
                           int n);
static uint32_t seen_seq;
static fx_published_t local;
static int32_t level_target;
static dsp_onepole_t level_smooth;
static int32_t buf_in_l[FX_BLOCK_MAX], buf_in_r[FX_BLOCK_MAX];
static int32_t buf_wet_l[FX_BLOCK_MAX], buf_wet_r[FX_BLOCK_MAX];

// ---- core 0 only
static const fx_def_t *current_def;
static uint8_t current_variant;
static void (*wait_hook)(void);

// ---------------------------------------------------------------- lock between the cores
#if defined(DSP_TARGET_RP2040)
// The SDK's unsafe spinlock calls (no interrupt masking: core 1 takes the lock inside its audio interrupt, core 0
// in thread context, and neither waits on the other with the lock held for long). They work with the RP2040's
// hardware spinlocks and with the software spinlocks the SDK uses by default on the RP2350 (erratum RP2350-E2),
// where reading the lock register directly, as this code did before, would never claim it.
static spin_lock_t *engine_lock;

static inline bool engine_trylock(void) {
    return spin_try_lock_unsafe(engine_lock);
}
static inline void engine_lock_blocking(void) {
    spin_lock_unsafe_blocking(engine_lock);
}
static inline void engine_unlock(void) {
    spin_unlock_unsafe(engine_lock);
}
#else
static volatile int engine_lock_flag;

static inline bool engine_trylock(void) {
    if (engine_lock_flag) {
        return false;
    }
    engine_lock_flag = 1;
    return true;
}
static inline void engine_lock_blocking(void) {
    engine_lock_flag = 1;
}
static inline void engine_unlock(void) {
    engine_lock_flag = 0;
}
#endif

// ---------------------------------------------------------------- core 0
void fx_engine_init(int16_t *arena_mem, uint32_t arena_words) {
#if defined(DSP_TARGET_RP2040)
    engine_lock = spin_lock_instance((uint)spin_lock_claim_unused(true));
#endif
    dsp_arena_init(&arena, arena_mem, arena_words);
    level_smooth.a = LEVEL_SMOOTH_A;
    engine_state = FX_ENGINE_MUTED;
}

void fx_engine_set_wait_hook(void (*hook)(void)) {
    wait_hook = hook;
}

static void publish(const fx_controls_t *ctl_in) {
    fx_controls_t ctl = *ctl_in;
    ctl.variant = current_variant;
    fx_published_t next;
    current_def->derive(&ctl, &next.coefs);

    // LEVEL: audio-taper law, 0 at CCW, 0 dB at CW (engine.js levelGain)
    float x = ctl.knob[0];
    float level = x <= 0.0f ? 0.0f : (powf(10.0f, 2.0f * x) - 1.0f) / 99.0f;
    float gain = level * current_def->out_gain[current_variant] * ANALOG_WET_TRIM;
    next.level_q12 = (int32_t)lrintf(gain * 4096.0f);

    published_seq++;  // odd: write in progress
    DSP_DMB();
    published = next;
    DSP_DMB();
    published_seq++;
}

void fx_engine_set_controls(const fx_controls_t *ctl) {
    if (current_def) {
        publish(ctl);
    }
}

bool fx_engine_load(uint8_t effect, uint8_t variant, const fx_controls_t *ctl) {
    if (effect >= fx_count) {
        return false;
    }
    const fx_def_t *def = fx_table[effect];
    if (variant >= def->variants) {
        variant = 0;
    }
    if (def->state_bytes > sizeof(state_mem)) {
        return false;
    }

    // fade the wet out (core 1 sets MUTED when the level has reached 0)
    mute_request = 1;
    DSP_DMB();
    for (int i = 0; i < LOAD_WAIT_STEPS && engine_state != FX_ENGINE_MUTED; i++) {
        if (wait_hook) {
            wait_hook();
        }
    }

    engine_lock_blocking();
    engine_state = FX_ENGINE_MUTED;
    run_apply = NULL;
    run_process = NULL;
    dsp_arena_reset(&arena);
    bool ok = def->init(state_mem, &arena, variant);
    if (ok) {
        current_def = def;
        current_variant = variant;
        run_apply = def->apply;
        run_process = def->process;
        level_smooth.s = 0;
        seen_seq = published_seq;
        publish(ctl);
    }
    engine_unlock();

    DSP_DMB();
    mute_request = 0;  // core 1 fades back in
    return ok;
}

fx_engine_state_t fx_engine_state(void) {
    return (fx_engine_state_t)engine_state;
}

const fx_def_t *fx_engine_current(void) {
    return current_def;
}

uint32_t fx_engine_arena_used_bytes(void) {
    return arena.used * sizeof(int16_t);
}

// ---------------------------------------------------------------- core 1
static void DSP_RAMFUNC(take_published)(void) {
    uint32_t seq = published_seq;
    if (seq == seen_seq || (seq & 1u)) {
        return;
    }
    DSP_DMB();
    // word copy through a volatile pointer: no memcpy call (it could be in flash)
    const volatile int32_t *src = (const volatile int32_t *)&published;
    int32_t *dst = (int32_t *)&local;
    for (unsigned i = 0; i < sizeof(local) / sizeof(int32_t); i++) {
        dst[i] = src[i];
    }
    DSP_DMB();
    if (published_seq != seq) {
        return;  // core 0 wrote meanwhile: take it next block
    }
    seen_seq = seq;
    run_apply(state_mem, &local.coefs);
    level_target = local.level_q12;
}

static void DSP_RAMFUNC(output_silence)(uint32_t *tx, int frames) {
    for (int k = 0; k < frames; k++) {
        tx[k] = 0;
    }
}

void DSP_RAMFUNC(fx_engine_process)(const uint32_t *rx, uint32_t *tx, int frames) {
    if (frames > FX_BLOCK_MAX || !engine_trylock()) {
        output_silence(tx, frames);
        return;
    }
    if (run_process == NULL) {
        engine_unlock();
        output_silence(tx, frames);
        return;
    }
    uint32_t muting = mute_request;
    if (engine_state == FX_ENGINE_MUTED) {
        if (muting) {
            engine_unlock();
            output_silence(tx, frames);
            return;
        }
        engine_state = FX_ENGINE_RUN;
    }
    take_published();

    for (int k = 0; k < frames; k++) {
        // codec int16 -> Q14 (left in the upper half-word, as I2S sends it first)
        buf_in_l[k] = ((int32_t)(int16_t)(rx[k] >> 16)) >> 1;
        buf_in_r[k] = ((int32_t)(int16_t)(rx[k] & 0xFFFFu)) >> 1;
    }
    run_process(state_mem, buf_in_l, buf_in_r, buf_wet_l, buf_wet_r, frames);

    int32_t target = muting ? 0 : level_target;
    int32_t g = 0;
    for (int k = 0; k < frames; k++) {
        g = dsp_lp(&level_smooth, target);
        // Q14 x Q12 -> int16 full scale: >> 11
        int32_t l = clamp16((clamp16(buf_wet_l[k]) * g) >> 11);
        int32_t r = clamp16((clamp16(buf_wet_r[k]) * g) >> 11);
        tx[k] = ((uint32_t)(uint16_t)l << 16) | (uint16_t)r;
    }
    if (muting) {
        engine_state = (g == 0) ? FX_ENGINE_MUTED : FX_ENGINE_FADING;
    } else {
        engine_state = FX_ENGINE_RUN;
    }
    engine_unlock();
}
