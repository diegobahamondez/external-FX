// Host test of the DSP brick's audio code (dsp/), compiled for the PC.
//
//   host_fx <out_dir>
//
// Writes impulse responses (stereo float32, 48 kHz) for the comparison with the JS listening-test engine and
// prints a JSON report: calibration, stability at maximum decay, delay timing, the engine's fade / load sequence.
// analyse.py runs it and compares with kicad/reverb/simulation/engine.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../dsp/fx.h"

#define RATE DSP_FS
#define ARENA_WORDS 90112  // same as the firmware (src/main.c)
#define AUDIO_BLOCK_HOST 32  // same as AUDIO_BLOCK in src/board.h

static int16_t arena_mem[ARENA_WORDS];
static uint32_t state_mem[1024];

// ---------------------------------------------------------------- noise as test_engine.js
typedef struct {
    uint32_t s;
} noise_t;

static double noise_uniform(noise_t *n) {
    n->s ^= n->s << 13;
    n->s ^= n->s >> 17;
    n->s ^= n->s << 5;
    return n->s / 4294967296.0 - 0.5;
}

static double noise_next(noise_t *n) {
    return (noise_uniform(n) + noise_uniform(n) + noise_uniform(n) + noise_uniform(n)) * 1.732;
}

static double *pink_noise(int len, uint32_t seed, double peak_target) {
    noise_t w = {seed};
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    double *out = malloc(sizeof(double) * len);
    double peak = 0;
    for (int i = 0; i < len; i++) {
        double x = noise_next(&w);
        b0 = 0.99886 * b0 + x * 0.0555179;
        b1 = 0.99332 * b1 + x * 0.0750759;
        b2 = 0.96900 * b2 + x * 0.1538520;
        b3 = 0.86650 * b3 + x * 0.3104856;
        b4 = 0.55000 * b4 + x * 0.5329522;
        b5 = -0.7616 * b5 - x * 0.0168980;
        out[i] = b0 + b1 + b2 + b3 + b4 + b5 + b6 + x * 0.5362;
        b6 = x * 0.115926;
        if (fabs(out[i]) > peak) {
            peak = fabs(out[i]);
        }
    }
    for (int i = 0; i < len; i++) {
        out[i] *= peak_target / peak;
    }
    return out;
}

// ---------------------------------------------------------------- run an effect directly
typedef struct {
    const fx_def_t *def;
    dsp_arena_t arena;
    fx_coefs_t coefs;
} runner_t;

static int runner_start(runner_t *r, int effect, int variant, const fx_controls_t *ctl) {
    r->def = fx_table[effect];
    dsp_arena_init(&r->arena, arena_mem, ARENA_WORDS);
    if (r->def->state_bytes > sizeof(state_mem)) {
        return 0;
    }
    if (!r->def->init(state_mem, &r->arena, (uint8_t)variant)) {
        return 0;
    }
    fx_controls_t c = *ctl;
    c.variant = (uint8_t)variant;
    r->def->derive(&c, &r->coefs);
    r->def->apply(state_mem, &r->coefs);
    return 1;
}

// in: mono double (full scale 1.0) fed to both channels; out: stereo interleaved double, x out_gain
static void runner_process(runner_t *r, int variant, const double *in, double *out, int len) {
    int32_t il[32], ir[32], ol[32], orr[32];
    double g = r->def->out_gain[variant];
    for (int pos = 0; pos < len; pos += 32) {
        int n = len - pos < 32 ? len - pos : 32;
        for (int k = 0; k < n; k++) {
            int32_t v = (int32_t)lrint(in[pos + k] * DSP_ONE);
            v = clamp16(v);
            il[k] = v;
            ir[k] = v;
        }
        r->def->process(state_mem, il, ir, ol, orr, n);
        for (int k = 0; k < n; k++) {
            out[2 * (pos + k)] = clamp16(ol[k]) * g / DSP_ONE;
            out[2 * (pos + k) + 1] = clamp16(orr[k]) * g / DSP_ONE;
        }
    }
}

static void write_f32(const char *dir, const char *name, const double *x, int count) {
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "cannot write %s\n", path);
        exit(1);
    }
    for (int i = 0; i < count; i++) {
        float v = (float)x[i];
        fwrite(&v, sizeof(v), 1, f);
    }
    fclose(f);
}

static double rms_stereo(const double *x, int start, int end) {
    double s = 0;
    for (int i = start; i < end; i++) {
        s += x[2 * i] * x[2 * i] + x[2 * i + 1] * x[2 * i + 1];
    }
    return sqrt(s / (2.0 * (end - start)));
}

static double rms_mono(const double *x, int start, int end) {
    double s = 0;
    for (int i = start; i < end; i++) {
        s += x[i] * x[i];
    }
    return sqrt(s / (end - start));
}

static double db(double x) {
    return x > 0 ? 20.0 * log10(x) : -999.0;
}

static fx_controls_t controls(float level, float tone, float k3, float k4) {
    fx_controls_t c;
    memset(&c, 0, sizeof(c));
    c.knob[0] = level;
    c.knob[1] = tone;
    c.knob[2] = k3;
    c.knob[3] = k4;
    return c;
}

// ---------------------------------------------------------------- engine path (packed frames, as on the chip)
static uint32_t pack(int16_t l, int16_t r) {
    return ((uint32_t)(uint16_t)l << 16) | (uint16_t)r;
}

static int16_t unpack_l(uint32_t w) {
    return (int16_t)(w >> 16);
}

static void silence_block(void) {
    uint32_t rx[AUDIO_BLOCK_HOST], tx[AUDIO_BLOCK_HOST];
    memset(rx, 0, sizeof(rx));
    fx_engine_process(rx, tx, AUDIO_BLOCK_HOST);
}

int main(int argc, char **argv) {
    const char *dir = argc > 1 ? argv[1] : ".";
    dsp_tables_init();
    printf("{\n");

    // ---- 1. impulse responses at the listening test's default settings (decay plate 0.53, hall 0.55)
    const float def_decay[2] = {0.53f, 0.55f};
    const char *ir_name[2] = {"fixed_ir_plate.f32", "fixed_ir_hall.f32"};
    int ir_len = RATE * 10;
    double *impulse = calloc(ir_len, sizeof(double));
    double *ir = malloc(sizeof(double) * 2 * ir_len);
    impulse[0] = 1.0;
    printf("  \"arena_bytes\": {");
    for (int v = 0; v < 2; v++) {
        runner_t r;
        fx_controls_t c = controls(1.0f, 1.0f, def_decay[v], 0.0f);
        if (!runner_start(&r, 0, v, &c)) {
            printf("\"error\": \"reverb variant %d does not fit\"}\n}\n", v);
            return 1;
        }
        printf("%s\"%s\": %u", v ? ", " : "", r.def->variant_name[v], (unsigned)(r.arena.used * 2));
        runner_process(&r, v, impulse, ir, ir_len);
        write_f32(dir, ir_name[v], ir, 2 * ir_len);
    }
    {
        runner_t r;
        fx_controls_t c = controls(1.0f, 1.0f, 0.5f, 0.5f);
        int ok = runner_start(&r, 1, 0, &c);
        printf(", \"Delay\": %u", ok ? (unsigned)(r.arena.used * 2) : 0u);
    }
    printf("},\n");

    // ---- 2. calibration: wet RMS / send RMS with pink noise at 0.25 peak (1.0 = calibrated as engine.js)
    int cal_len = RATE * 12;
    double *noise = pink_noise(cal_len, 4242, 0.25);
    double *wet = malloc(sizeof(double) * 2 * cal_len);
    printf("  \"calibration_wet_over_send\": {");
    for (int v = 0; v < 2; v++) {
        runner_t r;
        fx_controls_t c = controls(1.0f, 1.0f, def_decay[v], 0.0f);
        runner_start(&r, 0, v, &c);
        runner_process(&r, v, noise, wet, cal_len);
        double ratio = rms_stereo(wet, RATE * 4, cal_len) / rms_mono(noise, RATE * 4, cal_len);
        printf("%s\"%s\": %.4f", v ? ", " : "", r.def->variant_name[v], ratio);
    }
    printf("},\n");

    // ---- 3. stability: maximum decay, full-scale pink noise for 20 s, then 30 s of silence
    int st_len = RATE * 50;
    double *loud = pink_noise(st_len, 777, 1.0);
    for (int i = RATE * 20; i < st_len; i++) {
        loud[i] = 0.0;
    }
    double *st_out = malloc(sizeof(double) * 2 * st_len);
    printf("  \"stability_max_decay\": {");
    for (int v = 0; v < 2; v++) {
        runner_t r;
        fx_controls_t c = controls(1.0f, 1.0f, 1.0f, 0.0f);
        runner_start(&r, 0, v, &c);
        runner_process(&r, v, loud, st_out, st_len);
        double peak = 0;
        for (int i = 0; i < 2 * RATE * 20; i++) {
            if (fabs(st_out[i]) > peak) {
                peak = fabs(st_out[i]);
            }
        }
        printf("%s\"%s\": {\"peak_during_dBFS\": %.1f, \"rms_10s_after_dBFS\": %.1f, \"rms_29s_after_dBFS\": %.1f}",
               v ? ", " : "", r.def->variant_name[v], db(peak), db(rms_stereo(st_out, RATE * 30, RATE * 31)),
               db(rms_stereo(st_out, RATE * 49, RATE * 50)));
    }
    printf("},\n");

    // ---- 3b. interrupted noise (the realistic decay measurement): pink noise at 0.25 peak for 4 s, then 8 s of
    //      silence; white noise at -95 dBFS throughout (the codec's floor). The same input goes through the JS
    //      engine (decay_js.js) so both see identical samples.
    {
        int len = RATE * 12;
        double *in = pink_noise(len, 99, 0.25);
        noise_t floor_noise = {2024};
        double floor_rms = pow(10.0, -95.0 / 20.0);
        for (int i = 0; i < len; i++) {
            if (i >= RATE * 4) {
                in[i] = 0.0;
            }
            in[i] += noise_next(&floor_noise) * floor_rms;
        }
        write_f32(dir, "decay_input.f32", in, len);
        double *out = malloc(sizeof(double) * 2 * len);
        const char *names[2] = {"fixed_decay_plate.f32", "fixed_decay_hall.f32"};
        printf("  \"idle_floor_dBFS_last_2s\": {");
        for (int v = 0; v < 2; v++) {
            runner_t r;
            fx_controls_t c = controls(1.0f, 1.0f, def_decay[v], 0.0f);
            runner_start(&r, 0, v, &c);
            runner_process(&r, v, in, out, len);
            write_f32(dir, names[v], out, 2 * len);
            printf("%s\"%s\": %.1f", v ? ", " : "", r.def->variant_name[v], db(rms_stereo(out, RATE * 10, len)));
        }
        printf("},\n");
        free(in);
        free(out);
    }

    // ---- 4. delay timing: free time from knob 4, then synced to 120 BPM at 1/8 (0.25 s), ping-pong
    {
        int len = RATE * 2;
        double *imp = calloc(len, sizeof(double));
        double *out = malloc(sizeof(double) * 2 * len);
        imp[0] = 0.5;
        printf("  \"delay\": {");
        struct {
            const char *name;
            int variant;
            float k4;
            float bpm;
            int division;
        } cases[3] = {
            {"free_knob4_0.5", 0, 0.5f, 0.0f, 0},
            {"sync_120bpm_1-8", 0, 0.5f, 120.0f, 6},
            {"pingpong_120bpm_1-8", 1, 0.5f, 120.0f, 6},
        };
        for (int ci = 0; ci < 3; ci++) {
            runner_t r;
            fx_controls_t c = controls(1.0f, 1.0f, 0.5f, cases[ci].k4);
            c.bpm = cases[ci].bpm;
            c.division = (uint8_t)cases[ci].division;
            runner_start(&r, 1, cases[ci].variant, &c);
            runner_process(&r, cases[ci].variant, imp, out, len);
            int first_l = -1;
            int first_r = -1;
            for (int i = 0; i < len; i++) {
                if (first_l < 0 && fabs(out[2 * i]) > 0.1) {
                    first_l = i;
                }
                if (first_r < 0 && fabs(out[2 * i + 1]) > 0.05) {
                    first_r = i;
                }
            }
            double expect = cases[ci].bpm > 0 ? 60.0 / cases[ci].bpm * 0.5 : 0.02 * pow(45.0, cases[ci].k4);
            printf("%s\"%s\": {\"expected_ms\": %.2f, \"first_echo_L_ms\": %.2f, \"first_echo_R_ms\": %.2f}",
                   ci ? ", " : "", cases[ci].name, expect * 1000.0, first_l * 1000.0 / RATE,
                   first_r * 1000.0 / RATE);
        }
        printf("},\n");
        free(imp);
        free(out);
    }

    // ---- 5. engine: packed frames, fade in, effect switch while audio runs, LEVEL law
    {
        fx_engine_init(arena_mem, ARENA_WORDS);
        fx_engine_set_wait_hook(silence_block);
        fx_controls_t c = controls(1.0f, 1.0f, 0.53f, 0.0f);
        int ok_load = fx_engine_load(0, 0, &c);

        // a 1 kHz sine at -12 dBFS into L and R; measure the wet after the fade-in
        uint32_t rx[AUDIO_BLOCK_HOST], tx[AUDIO_BLOCK_HOST];
        int blocks = RATE / AUDIO_BLOCK_HOST * 3;
        double sum2 = 0;
        int count = 0;
        long phase = 0;
        int max_abs = 0;
        for (int b = 0; b < blocks; b++) {
            for (int k = 0; k < AUDIO_BLOCK_HOST; k++) {
                int16_t s = (int16_t)lrint(0.25 * 32767.0 * sin(2.0 * M_PI * 1000.0 * phase / RATE));
                phase++;
                rx[k] = pack(s, s);
            }
            fx_engine_process(rx, tx, AUDIO_BLOCK_HOST);
            if (b > blocks / 2) {
                for (int k = 0; k < AUDIO_BLOCK_HOST; k++) {
                    int v = unpack_l(tx[k]);
                    sum2 += (double)v * v;
                    count++;
                    if (abs(v) > max_abs) {
                        max_abs = abs(v);
                    }
                }
            }
        }
        double wet_rms = sqrt(sum2 / count) / 32768.0;
        int state_before = fx_engine_state();

        // switch to the delay while audio runs (the wait hook keeps feeding blocks)
        fx_controls_t cd = controls(1.0f, 1.0f, 0.3f, 0.5f);
        int ok_switch = fx_engine_load(1, 1, &cd);
        int state_after_load = fx_engine_state();
        for (int b = 0; b < 200; b++) {
            fx_engine_process(rx, tx, AUDIO_BLOCK_HOST);
        }
        int state_running = fx_engine_state();

        // LEVEL fully CCW must give silence
        fx_controls_t c0 = controls(0.0f, 1.0f, 0.3f, 0.5f);
        fx_engine_set_controls(&c0);
        int residual = 0;
        for (int b = 0; b < 400; b++) {
            fx_engine_process(rx, tx, AUDIO_BLOCK_HOST);
        }
        for (int k = 0; k < AUDIO_BLOCK_HOST; k++) {
            if (abs(unpack_l(tx[k])) > residual) {
                residual = abs(unpack_l(tx[k]));
            }
        }
        printf("  \"engine\": {\"load_ok\": %d, \"plate_wet_rms_dBFS_for_-12dBFS_sine\": %.1f, \"plate_wet_peak\": %d, "
               "\"state_running\": %d, \"switch_ok\": %d, \"state_after_load\": %d, \"state_after_fade_in\": %d, "
               "\"current\": \"%s\", \"level_ccw_residual\": %d}\n",
               ok_load, db(wet_rms), max_abs, state_before, ok_switch, state_after_load, state_running,
               fx_engine_current()->name, residual);
    }
    printf("}\n");
    return 0;
}
