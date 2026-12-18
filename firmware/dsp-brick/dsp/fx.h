// DSP brick: effect interface and the shared wet path (engine).
//
// One firmware holds every effect (docs/stack-interface.md 6a). An effect is a table of functions:
//
//   init     core 0, while the engine is muted: take delay memory from the arena, set constant state.
//   derive   core 0, float allowed: knobs / tempo / division -> a block of integer coefficients.
//   apply    core 1, RAM, integer: copy the coefficients into the running state (cheap, once per block).
//   process  core 1, RAM, integer: one block of Q14 stereo in -> Q14 stereo wet out.
//
// Knob 1 is LEVEL for every effect and is applied by the engine (fx_engine.c), with the effect's output
// normalisation. Knobs 2-4 belong to the effect.

#ifndef FX_H
#define FX_H

#include "dsp_core.h"

#define FX_KNOBS 4
#define FX_COEF_WORDS 40
#define FX_MAX_VARIANTS 4
#define FX_BLOCK_MAX 64

typedef struct {
    float knob[FX_KNOBS];  // 0..1, clockwise = 1. knob[0] = LEVEL
    float bpm;             // tempo from the control brick, 0 = none (standalone or no sync)
    uint8_t division;      // index into fx_divisions, 0 = FREE (knob 4 sets the time)
    uint8_t variant;
} fx_controls_t;

typedef struct {
    int32_t w[FX_COEF_WORDS];
} fx_coefs_t;

typedef struct {
    const char *name;
    const char *display;  // up to 4 characters for the control brick's 7-segment display
    uint8_t variants;
    const char *variant_name[FX_MAX_VARIANTS];
    const char *variant_display[FX_MAX_VARIANTS];
    float out_gain[FX_MAX_VARIANTS];  // wet normalisation per variant (engine.js calibration)
    uint32_t state_bytes;
    bool (*init)(void *state, dsp_arena_t *arena, uint8_t variant);
    void (*derive)(const fx_controls_t *ctl, fx_coefs_t *out);
    void (*apply)(void *state, const fx_coefs_t *coefs);
    void (*process)(void *state, const int32_t *in_l, const int32_t *in_r, int32_t *out_l, int32_t *out_r, int n);
} fx_def_t;

// ---------------------------------------------------------------- effect table (fx_table.c)
extern const fx_def_t *const fx_table[];
extern const uint8_t fx_count;

// ---------------------------------------------------------------- note divisions for DIV- / DIV+
typedef struct {
    const char *display;
    float beats;  // length in quarter notes
} fx_division_t;

extern const fx_division_t fx_divisions[];
extern const uint8_t fx_division_count;

// seconds for a division at a tempo; returns free_s when division is FREE or no tempo is known.
// Longer than max_s: halved until it fits (keeps the rhythm).
float fx_division_seconds(const fx_controls_t *ctl, float free_s, float max_s);

// wet tone law shared by the effects: knob 0..1 -> 1.5 .. 16 kHz (engine.js)
float fx_tone_hz(float knob);

// ---------------------------------------------------------------- engine (fx_engine.c)
// Core 1 calls fx_engine_process() for every audio block. Core 0 drives everything else.
typedef enum {
    FX_ENGINE_RUN = 0,
    FX_ENGINE_FADING = 1,
    FX_ENGINE_MUTED = 2,
} fx_engine_state_t;

void fx_engine_init(int16_t *arena_mem, uint32_t arena_words);

// core 0. Fades the wet out, loads the effect and variant, fades in. Blocks until the engine is muted
// (about 80 ms); call from the main loop, not from an interrupt. Returns false if the effect does not fit.
bool fx_engine_load(uint8_t effect, uint8_t variant, const fx_controls_t *ctl);

// core 0: new knob / tempo values. Cheap enough for every control-loop pass.
void fx_engine_set_controls(const fx_controls_t *ctl);

// core 1: rx / tx are packed I2S frames (left << 16 | right, as the PIO moves them).
void fx_engine_process(const uint32_t *rx, uint32_t *tx, int frames);

// host tests and the mute wait use these
fx_engine_state_t fx_engine_state(void);
const fx_def_t *fx_engine_current(void);
uint32_t fx_engine_arena_used_bytes(void);

// for the host build: core 0 and core 1 are the same thread, so the fade wait cannot spin
void fx_engine_set_wait_hook(void (*hook)(void));

#endif
