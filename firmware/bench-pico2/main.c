// Pico 2 benchmark: cycles per sample of the DSP brick's effects on one RP2350 Cortex-M33 core.
//
// Open item 18 of docs/stack-interface.md: "One RP2350 core can do the DSP brick's job" is an estimate until
// this runs. The audio code is the DSP brick's own dsp/ folder, unchanged, run through fx_engine_process() in
// 32-frame blocks of packed I2S words, exactly as the brick's core 1 interrupt runs it.
//
// Each block is timed with this core's SysTick at the processor clock, interrupts off. Two runs per effect:
//   idle    core 1 asleep (best case)
//   busy    core 1 copying 32 kB blocks around SRAM nonstop (worse than the control brick's display traffic)
//
// Results repeat on USB serial every 5 s (any terminal, any baud). LED: toggles at each of the 8 runs while
// measuring (about 25 s in all), then a short flash every second.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "hardware/clocks.h"
#include "hardware/structs/systick.h"
#include "hardware/sync.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"

#include "fx.h"

#define BLOCK 32               // frames per block, as AUDIO_BLOCK in firmware/dsp-brick/src/audio_io.h
#define RATE 48000
#define ARENA_WORDS 90112      // 176 kB, as firmware/dsp-brick/src/main.c
#define WARMUP_BLOCKS 1500     // 1 s: fade-in, level smoothing and the delay lines filled with noise
#define MEASURE_BLOCKS 4500    // 3 s

static int16_t arena[ARENA_WORDS];

typedef struct {
    const char *name;
    uint8_t effect;
    uint8_t variant;
    float knob[4];  // LEVEL, TONE, DECAY / FEEDBACK, PRE-DELAY / TIME: the heaviest settings
} bench_case_t;

static const bench_case_t cases[] = {
    {"reverb plate", 0, 0, {1.0f, 0.5f, 1.0f, 1.0f}},
    {"reverb hall", 0, 1, {1.0f, 0.5f, 1.0f, 1.0f}},
    {"delay stereo", 1, 0, {1.0f, 0.5f, 1.0f, 1.0f}},
    {"delay ping-pong", 1, 1, {1.0f, 0.5f, 1.0f, 1.0f}},
};
#define CASE_COUNT (sizeof(cases) / sizeof(cases[0]))

typedef struct {
    uint32_t min_block;
    uint32_t max_block;
    uint64_t sum;
    uint32_t blocks;
    uint32_t derive_cycles;  // fx_engine_set_controls(): the float work core 0 does on a knob change
    float wet_dbfs;          // RMS of the wet, left: proves the effect actually ran
    bool loaded;
} bench_result_t;

static bench_result_t results[CASE_COUNT][2];
static uint32_t timer_overhead;
static volatile bool core1_busy;
static volatile bool core1_running;
static volatile uint32_t core1_bytes;

// ---------------------------------------------------------------- cycle counter
static inline uint32_t cycles_now(void) {
    return systick_hw->cvr;  // counts down, 24 bits
}

static inline uint32_t cycles_since(uint32_t start) {
    return (start - systick_hw->cvr) & 0x00FFFFFFu;
}

static void cycles_init(void) {
    systick_hw->rvr = 0x00FFFFFFu;
    systick_hw->cvr = 0;
    systick_hw->csr = (1u << 2) | 1u;  // processor clock, enabled, no interrupt
}

// ---------------------------------------------------------------- test signal
static uint32_t noise_state = 12345u;

static int16_t noise_sample(void) {
    noise_state = noise_state * 1664525u + 1013904223u;
    return (int16_t)((int32_t)noise_state >> 19);  // about -12 dBFS white noise
}

static void fill_noise(uint32_t *rx) {
    for (int i = 0; i < BLOCK; i++) {
        uint16_t l = (uint16_t)noise_sample();
        uint16_t r = (uint16_t)noise_sample();
        rx[i] = ((uint32_t)l << 16) | r;
    }
}

static void silence_block(void) {
    uint32_t rx[BLOCK];
    uint32_t tx[BLOCK];
    memset(rx, 0, sizeof(rx));
    fx_engine_process(rx, tx, BLOCK);
}

// ---------------------------------------------------------------- core 1: bus traffic
static uint32_t traffic_a[8192];
static uint32_t traffic_b[8192];

static void core1_traffic(void) {
    core1_running = true;
    while (true) {
        if (!core1_busy) {
            __wfe();
            continue;
        }
        for (int i = 0; i < 8192; i++) {
            traffic_b[i] = traffic_a[i] + 1u;
        }
        for (int i = 0; i < 8192; i++) {
            traffic_a[i] = traffic_b[i] ^ 0x5A5A5A5Au;
        }
        core1_bytes += 2u * sizeof(traffic_a);
    }
}

// ---------------------------------------------------------------- one measurement
static void run_case(const bench_case_t *bc, bench_result_t *res) {
    fx_controls_t ctl;
    memset(&ctl, 0, sizeof(ctl));
    for (int k = 0; k < 4; k++) {
        ctl.knob[k] = bc->knob[k];
    }
    ctl.variant = bc->variant;

    memset(res, 0, sizeof(*res));
    res->min_block = 0xFFFFFFFFu;
    res->loaded = fx_engine_load(bc->effect, bc->variant, &ctl);
    if (!res->loaded) {
        return;
    }

    uint32_t t0 = cycles_now();
    fx_engine_set_controls(&ctl);
    res->derive_cycles = cycles_since(t0) - timer_overhead;

    uint32_t rx[BLOCK];
    uint32_t tx[BLOCK];
    for (int b = 0; b < WARMUP_BLOCKS; b++) {
        fill_noise(rx);
        fx_engine_process(rx, tx, BLOCK);
    }

    double sum2 = 0.0;
    for (int b = 0; b < MEASURE_BLOCKS; b++) {
        fill_noise(rx);
        uint32_t irq = save_and_disable_interrupts();
        uint32_t start = cycles_now();
        fx_engine_process(rx, tx, BLOCK);
        uint32_t c = cycles_since(start) - timer_overhead;
        restore_interrupts(irq);

        res->sum += c;
        res->blocks++;
        if (c < res->min_block) {
            res->min_block = c;
        }
        if (c > res->max_block) {
            res->max_block = c;
        }
        for (int i = 0; i < BLOCK; i++) {
            double v = (int16_t)(tx[i] >> 16) / 32768.0;
            sum2 += v * v;
        }
    }
    double rms = sqrt(sum2 / ((double)MEASURE_BLOCKS * BLOCK));
    res->wet_dbfs = rms > 0.0 ? (float)(20.0 * log10(rms)) : -200.0f;
}

// ---------------------------------------------------------------- report
static void print_report(void) {
    uint32_t clk = clock_get_hz(clk_sys);
    float budget = (float)clk / RATE;
    float budget_150 = 150e6f / RATE;

    printf("\n==== DSP brick effects on one RP2350 Cortex-M33 core (firmware/bench-pico2) ====\n");
    printf("clk_sys %lu Hz, %d frames per block, %d kHz: budget %.0f cycles per stereo frame (%.0f at 150 MHz)\n",
           (unsigned long)clk, BLOCK, RATE / 1000, (double)budget, (double)budget_150);
    printf("cycles per stereo frame (one L + R sample pair), whole engine path; timer overhead %lu removed\n\n",
           (unsigned long)timer_overhead);
    printf("%-16s %-5s %8s %8s %8s %8s %9s %9s\n", "effect", "core1", "min", "mean", "max", "max %", "derive",
           "wet dBFS");
    for (unsigned c = 0; c < CASE_COUNT; c++) {
        for (int busy = 0; busy < 2; busy++) {
            const bench_result_t *r = &results[c][busy];
            if (!r->loaded) {
                printf("%-16s %-5s  did not load (arena too small?)\n", cases[c].name, busy ? "busy" : "idle");
                continue;
            }
            float mean = (float)r->sum / r->blocks / BLOCK;
            float mn = (float)r->min_block / BLOCK;
            float mx = (float)r->max_block / BLOCK;
            printf("%-16s %-5s %8.0f %8.0f %8.0f %7.1f%% %9lu %9.1f\n", cases[c].name, busy ? "busy" : "idle",
                   (double)mn, (double)mean, (double)mx, (double)(100.0f * mx / budget),
                   (unsigned long)r->derive_cycles, (double)r->wet_dbfs);
        }
    }

    float worst = 0.0f;
    const char *worst_name = "";
    for (unsigned c = 0; c < CASE_COUNT; c++) {
        for (int busy = 0; busy < 2; busy++) {
            float mx = (float)results[c][busy].max_block / BLOCK;
            if (results[c][busy].loaded && mx > worst) {
                worst = mx;
                worst_name = cases[c].name;
            }
        }
    }
    printf("\nWORST: %s, %.0f cycles per frame = %.1f %% of one core at %lu MHz (%.1f %% at 150 MHz)\n", worst_name,
           (double)worst, (double)(100.0f * worst / budget), (unsigned long)(clk / 1000000u),
           (double)(100.0f * worst / budget_150));
    printf("Compare: RP2040 DSP brick, hall about 2200 cycles per frame by count (53 %% of 200 MHz).\n");
    printf("Copy this whole block into docs/stack-interface.md open item 18.\n");
}

int main(void) {
    stdio_init_all();
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);

    cycles_init();
    uint32_t t0 = cycles_now();
    timer_overhead = cycles_since(t0);

    multicore_launch_core1(core1_traffic);
    while (!core1_running) {
        tight_loop_contents();
    }

    dsp_tables_init();
    fx_engine_init(arena, ARENA_WORDS);
    fx_engine_set_wait_hook(silence_block);

    for (unsigned c = 0; c < CASE_COUNT; c++) {
        for (int busy = 0; busy < 2; busy++) {
            gpio_xor_mask(1u << PICO_DEFAULT_LED_PIN);
            core1_busy = busy;
            __sev();
            sleep_ms(2);
            run_case(&cases[c], &results[c][busy]);
            core1_busy = false;
        }
    }

    while (true) {
        print_report();
        for (int i = 0; i < 5; i++) {
            gpio_put(PICO_DEFAULT_LED_PIN, 1);
            sleep_ms(100);
            gpio_put(PICO_DEFAULT_LED_PIN, 0);
            sleep_ms(900);
        }
    }
}
