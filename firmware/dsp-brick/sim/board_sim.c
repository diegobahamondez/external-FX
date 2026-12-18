// Virtual DSP brick: the firmware's audio code (dsp/, bit-exact, the same C that runs on core 1) inside a model of
// the board around it. Built as a DLL for the demo renderer (render_demos.py) and as WebAssembly for the
// browser page (firmware_listening_test.html), so both run identical code.
//
// Signal path, values from kicad/reverb/reverb.kicad_sch (docs/stack-interface.md 6):
//
//   in (V) -> stage 1: inverting buffer (22k / 22k), clips at about 3.8 V peak (NE5532 on 12 V, +10.8 dBu)
//          -> codec feed: 10k / 10k to VBIAS, loaded by the codec's 20k: x 0.40, 1 uF coupling
//          -> ES8388 ADC: 1 V rms full scale, 95 dB SNR, THD+N -85 dB, 16-bit words
//          -> firmware: fx_engine_process() on 32-frame blocks, 2 blocks of DMA buffering
//          -> ES8388 DAC: 1 V rms full scale, 96 dB SNR, THD+N -83 dB
//          -> 2.2 uF + 10k into stage 2: out = in - 2.2 x DAC (inverting summer, feedback 22k), clips at 3.8 V
//          -> 10 uF + 470 ohm into the next brick's 10k
//
// Not modelled (cannot be, before a board exists): layout noise and ground currents, supply ripple, clock
// jitter, the codec's exact converter filters and latency (an assumed group delay is used), part tolerances
// (the codec's gain error is +-5 %), knob ADC noise.

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "../dsp/fx.h"

#if defined(__wasm__)
#define SIM_EXPORT __attribute__((visibility("default")))
#elif defined(_WIN32)
#define SIM_EXPORT __declspec(dllexport)
#else
#define SIM_EXPORT __attribute__((visibility("default")))
#endif

#define BLOCK 32
#define MAX_FRAMES 4096
#define ARENA_WORDS 90112

// ---- board constants
#define CLIP_V 3.80f                 // NE5532 stage swing on 11.6 V: +10.8 dBu peak
#define FEED_GAIN 0.40f              // codec feed divider
#define WET_GAIN 2.2f                // 22k / 10k
#define CODEC_FS_PEAK 1.41421356f    // 1 V rms full scale (AVDD 3.3 V)
#define ADC_NOISE_DBFS -95.0f
#define DAC_NOISE_DBFS -96.0f
#define ADC_THD_DB -85.0f
#define DAC_THD_DB -83.0f
#define ANALOG_NOISE_DBU -100.0f     // resistor + NE5532 noise at the output, 20 kHz bandwidth (estimate)
#define OUT_LOAD_RATIO (10000.0f / 10470.0f)
#define FIRMWARE_LATENCY_FRAMES (2 * BLOCK)
#define CODEC_DELAY_FRAMES_DEFAULT 24  // ADC + DAC group delay: ASSUMED (not in the datasheet), measure on the board

static int16_t arena[ARENA_WORDS];

typedef struct {
    float a;
    float y;
} hp1_t;

typedef struct {
    uint32_t s;
} rng_t;

static float in_l[MAX_FRAMES], in_r[MAX_FRAMES], out_l[MAX_FRAMES], out_r[MAX_FRAMES];
static float wet_l[MAX_FRAMES], wet_r[MAX_FRAMES];  // DAC contribution at the output, for meters

static hp1_t hp_feed[2], hp_wet[2];
static rng_t rng;
static uint32_t rx[BLOCK], tx[BLOCK];
static uint32_t latency_buf[512];
static int latency_frames;
static int latency_w;
static int initialised;
static fx_controls_t controls;
static int cur_effect = -1, cur_variant = -1;
static float adc_k3, dac_k3;
static float adc_noise, dac_noise, analog_noise;
static int bypass_wet;

// clip counters since the last sim_reset_stats()
static uint32_t clip_stage1, clip_adc, clip_dac, clip_stage2;
static float peak_out, peak_wet, peak_adc;

static float rnd_gauss(void) {
    // sum of 4 uniforms, unit variance
    float s = 0.0f;
    for (int i = 0; i < 4; i++) {
        rng.s ^= rng.s << 13;
        rng.s ^= rng.s >> 17;
        rng.s ^= rng.s << 5;
        s += (float)rng.s / 4294967296.0f - 0.5f;
    }
    return s * 1.7320508f;
}

static float hp1(hp1_t *f, float x) {
    // y = x - lowpass(x)
    f->y += f->a * (x - f->y);
    return x - f->y;
}

static void hp1_init(hp1_t *f, float fc) {
    f->a = 1.0f - expf(-2.0f * 3.14159265f * fc / DSP_FS);
    f->y = 0.0f;
}

static float clip_count(float v, float lim, uint32_t *counter) {
    if (v > lim) {
        (*counter)++;
        return lim;
    }
    if (v < -lim) {
        (*counter)++;
        return -lim;
    }
    return v;
}

static void wait_hook(void) {
    uint32_t r[BLOCK], t[BLOCK];
    memset(r, 0, sizeof(r));
    fx_engine_process(r, t, BLOCK);
}

static void apply_controls(void) {
    if (controls.variant != cur_variant || cur_effect < 0) {
        return;
    }
    fx_engine_set_controls(&controls);
}

SIM_EXPORT void sim_init(uint32_t seed) {
    dsp_tables_init();
    fx_engine_init(arena, ARENA_WORDS);
    fx_engine_set_wait_hook(wait_hook);
    rng.s = seed ? seed : 1;
    for (int c = 0; c < 2; c++) {
        hp1_init(&hp_feed[c], 6.0f);  // 1 uF into the codec's 20k (+ source)
        hp1_init(&hp_wet[c], 7.9f);   // 2.2 uF into 10k
    }
    latency_frames = FIRMWARE_LATENCY_FRAMES + CODEC_DELAY_FRAMES_DEFAULT;
    memset(latency_buf, 0, sizeof(latency_buf));
    latency_w = 0;
    // cubic term giving the datasheet THD at full scale: HD3 = k3 / 4 for a full-scale sine
    adc_k3 = 4.0f * powf(10.0f, ADC_THD_DB / 20.0f);
    dac_k3 = 4.0f * powf(10.0f, DAC_THD_DB / 20.0f);
    // SNR is relative to a full-scale sine (rms = 0.707 of full-scale peak, the codec unit here)
    adc_noise = powf(10.0f, ADC_NOISE_DBFS / 20.0f) / 1.41421356f;
    dac_noise = powf(10.0f, DAC_NOISE_DBFS / 20.0f) / 1.41421356f;
    analog_noise = 0.7746f * powf(10.0f, ANALOG_NOISE_DBU / 20.0f);
    memset(&controls, 0, sizeof(controls));
    controls.knob[0] = 0.6f;
    controls.knob[1] = 0.75f;
    controls.knob[2] = 0.53f;
    controls.knob[3] = 0.0f;
    cur_effect = -1;
    initialised = 1;
}

// effect 0 = reverb, 1 = delay; variant per effect. Knobs 0..1. bpm 0 = none. division index (fx_divisions).
SIM_EXPORT int sim_set(int effect, int variant, float k1, float k2, float k3, float k4, float bpm, int division) {
    if (!initialised) {
        sim_init(1);
    }
    controls.knob[0] = k1;
    controls.knob[1] = k2;
    controls.knob[2] = k3;
    controls.knob[3] = k4;
    controls.bpm = bpm;
    controls.division = (uint8_t)division;
    controls.variant = (uint8_t)variant;
    if (effect != cur_effect || variant != cur_variant) {
        if (!fx_engine_load((uint8_t)effect, (uint8_t)variant, &controls)) {
            return 0;
        }
        cur_effect = effect;
        cur_variant = variant;
    }
    apply_controls();
    return 1;
}

SIM_EXPORT void sim_set_codec_delay(int frames) {
    if (frames < 0) {
        frames = 0;
    }
    if (frames > 400) {
        frames = 400;
    }
    latency_frames = FIRMWARE_LATENCY_FRAMES + frames;
}

SIM_EXPORT void sim_set_bypass(int on) {
    bypass_wet = on;
}

SIM_EXPORT float *sim_buffer(int which) {
    switch (which) {
        case 0:
            return in_l;
        case 1:
            return in_r;
        case 2:
            return out_l;
        case 3:
            return out_r;
        case 4:
            return wet_l;
        default:
            return wet_r;
    }
}

SIM_EXPORT void sim_reset_stats(void) {
    clip_stage1 = clip_adc = clip_dac = clip_stage2 = 0;
    peak_out = peak_wet = peak_adc = 0.0f;
}

// 0 stage-1 clips, 1 ADC clips, 2 DAC clips, 3 stage-2 clips (samples), 4 peak out V, 5 peak wet V, 6 peak ADC (FS)
SIM_EXPORT float sim_stat(int which) {
    switch (which) {
        case 0:
            return (float)clip_stage1;
        case 1:
            return (float)clip_adc;
        case 2:
            return (float)clip_dac;
        case 3:
            return (float)clip_stage2;
        case 4:
            return peak_out;
        case 5:
            return peak_wet;
        default:
            return peak_adc;
    }
}

SIM_EXPORT int sim_latency_frames(void) {
    return latency_frames;
}

// Process n frames (n a multiple of 32, at most MAX_FRAMES) from in_l / in_r (volts at the brick's input) to
// out_l / out_r (volts into the next brick's 10k).
SIM_EXPORT void sim_process(int n) {
    if (!initialised) {
        sim_init(1);
    }
    for (int base = 0; base < n; base += BLOCK) {
        float s1[2][BLOCK];
        // ---- analog in -> ADC words
        for (int k = 0; k < BLOCK; k++) {
            int16_t code[2];
            for (int c = 0; c < 2; c++) {
                float x = c ? in_r[base + k] : in_l[base + k];
                float st1 = clip_count(-x, CLIP_V, &clip_stage1);  // stage 1 inverts
                s1[c][k] = st1;
                float v = hp1(&hp_feed[c], st1 * FEED_GAIN);
                float u = v / CODEC_FS_PEAK;  // codec units, 1.0 = full scale
                float au = fabsf(u);
                if (au > peak_adc) {
                    peak_adc = au;
                }
                u = u - adc_k3 * u * u * u + rnd_gauss() * adc_noise;
                float q = u * 32768.0f;
                if (q > 32767.0f || q < -32768.0f) {
                    clip_adc++;
                    q = q > 0 ? 32767.0f : -32768.0f;
                }
                code[c] = (int16_t)lrintf(q);
            }
            rx[k] = ((uint32_t)(uint16_t)code[0] << 16) | (uint16_t)code[1];
        }

        // ---- the firmware (bit-exact)
        fx_engine_process(rx, tx, BLOCK);

        // ---- DMA buffering + codec group delay, DAC, analog out
        for (int k = 0; k < BLOCK; k++) {
            latency_buf[latency_w] = tx[k];
            int r = latency_w - latency_frames;
            if (r < 0) {
                r += 512;
            }
            uint32_t word = latency_buf[r];
            latency_w = (latency_w + 1) & 511;

            for (int c = 0; c < 2; c++) {
                int16_t code = c ? (int16_t)(word & 0xFFFFu) : (int16_t)(word >> 16);
                float u = (float)code / 32768.0f;
                if (code == 32767 || code == -32768) {
                    clip_dac++;
                }
                u = u - dac_k3 * u * u * u + rnd_gauss() * dac_noise;
                float dac_v = hp1(&hp_wet[c], u * CODEC_FS_PEAK);
                if (bypass_wet) {
                    dac_v = 0.0f;
                }
                float wet_out = -WET_GAIN * dac_v;           // stage 2 inverts the wet ...
                float st2 = -s1[c][k] + wet_out;              // ... and the dry (stage 1 output, inverted again)
                st2 = clip_count(st2, CLIP_V, &clip_stage2);
                float out = st2 * OUT_LOAD_RATIO + rnd_gauss() * analog_noise;
                float aw = fabsf(wet_out);
                if (aw > peak_wet) {
                    peak_wet = aw;
                }
                if (fabsf(out) > peak_out) {
                    peak_out = fabsf(out);
                }
                if (c) {
                    out_r[base + k] = out;
                    wet_r[base + k] = wet_out * OUT_LOAD_RATIO;
                } else {
                    out_l[base + k] = out;
                    wet_l[base + k] = wet_out * OUT_LOAD_RATIO;
                }
            }
        }
    }
}
