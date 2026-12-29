// DSP brick firmware: RP2040 + ES8388 (kicad/reverb). One firmware holds every effect (docs/stack-interface.md 6a).
//
// Core 1: audio only (DMA interrupt -> fx_engine_process), everything in RAM.
// Core 0: this file. A 1 ms loop reads the knobs and buttons, runs the panel gestures, the LED, the stack I2C
// slave and the settings, and hands new coefficients to core 1.
//
// Works standalone with no I2C master (stack-interface 1b rule 3): the knobs and DIV buttons do everything; a
// tempo from the control brick only adds tempo-synced divisions.
//
// Panel (stack-interface 3 and 6a):
//   knob 1 LEVEL (every effect), knobs 2-4 per effect (reverb: TONE, DECAY, PRE-DELAY; delay: TONE, FEEDBACK, TIME)
//   DIV- / DIV+         step the note division of the time / pre-delay (FREE = knob 4 sets it)
//   both, short         variant (reverb: plate / hall; delay: stereo / ping-pong)
//   both, hold 2 s      effect select: DIV- / DIV+ step, a 2 s pause confirms; the wet fades out and in and the
//                       choice is saved. LED: N blinks = effect N, while selecting and after every change.

#include <stdio.h>
#include <string.h>

#include "audio_io.h"
#include "board.h"
#include "controls.h"
#include "es8388.h"
#include "fx.h"
#include "hardware/clocks.h"
#include "led.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "settings.h"
#include "stack_i2c.h"

#define ARENA_WORDS 90112  // 176 kB of delay memory shared by the effects (largest user: delay, 173 kB)
#define SELECT_CONFIRM_MS 2000
#define STATUS_PRINT_MS 2000

static int16_t arena[ARENA_WORDS];

typedef enum {
    UI_NORMAL,
    UI_SELECT,
} ui_mode_t;

static settings_t settings;
static fx_controls_t ctl;
static ui_mode_t ui_mode = UI_NORMAL;
static uint8_t select_candidate;
static uint32_t select_last_ms;
static bool codec_ok;
static bool tempo_sync = true;
static float tempo_bpm;
static volatile bool core1_ready;

// ---------------------------------------------------------------- core 1
static void __not_in_flash_func(core1_main)(void) {
    audio_start();  // flash code, but it runs before any settings save can happen (core 0 waits for core1_ready)
    core1_ready = true;
    while (true) {
        __wfi();
    }
}

// ---------------------------------------------------------------- helpers
static uint32_t now_ms(void) {
    return to_ms_since_boot(get_absolute_time());
}

static void wait_1ms(void) {
    sleep_ms(1);
}

static const fx_def_t *effect_def(void) {
    return fx_table[settings.effect];
}

static void update_controls_from_knobs(void) {
    for (int i = 0; i < FX_KNOBS; i++) {
        ctl.knob[i] = controls_knob(i);
    }
    ctl.bpm = tempo_sync ? tempo_bpm : 0.0f;
    ctl.division = settings.division[settings.effect];
    ctl.variant = settings.variant[settings.effect];
}

static void publish_selection(void) {
    const fx_def_t *d = effect_def();
    stack_i2c_set_selection((uint8_t)(settings.effect + 1), settings.variant[settings.effect],
                            settings.division[settings.effect], d->display);
}

static void load_current_effect(void) {
    update_controls_from_knobs();
    if (!fx_engine_load(settings.effect, ctl.variant, &ctl)) {
        printf("effect %u does not fit, falling back to effect 1\n", settings.effect + 1);
        settings.effect = 0;
        update_controls_from_knobs();
        fx_engine_load(0, ctl.variant, &ctl);
    }
    const fx_def_t *d = effect_def();
    printf("effect %u %s / %s, delay memory %lu bytes\n", settings.effect + 1, d->name,
           d->variant_name[ctl.variant], (unsigned long)fx_engine_arena_used_bytes());
    publish_selection();
}

static void change_division(int step) {
    int n = settings.division[settings.effect] + step;
    if (n < 0) {
        n = 0;
    }
    if (n >= fx_division_count) {
        n = fx_division_count - 1;
    }
    settings.division[settings.effect] = (uint8_t)n;
    settings_changed(&settings);
    update_controls_from_knobs();
    fx_engine_set_controls(&ctl);
    publish_selection();
    stack_i2c_report_event(step < 0 ? EVENT_DIV_MINUS : EVENT_DIV_PLUS, fx_divisions[n].display);
    led_ack();
}

static void set_variant(uint8_t v) {
    const fx_def_t *d = effect_def();
    if (v >= d->variants) {
        v = 0;
    }
    settings.variant[settings.effect] = v;
    settings_changed(&settings);
    load_current_effect();  // a variant can be a different algorithm: fade out, load, fade in
    stack_i2c_report_event(EVENT_VARIANT, d->variant_display[v]);
    led_ack();
}

static void set_effect(uint8_t effect) {
    if (effect >= fx_count) {
        return;
    }
    if (effect != settings.effect) {
        settings.effect = effect;
        settings_changed(&settings);
        load_current_effect();
    }
    stack_i2c_report_event(EVENT_EFFECT, effect_def()->display);
    led_blink_code(settings.effect + 1);
}

// ---------------------------------------------------------------- panel gestures
static void handle_button(button_event_t e) {
    if (ui_mode == UI_NORMAL) {
        switch (e) {
            case BTN_EV_MINUS:
                change_division(-1);
                break;
            case BTN_EV_PLUS:
                change_division(+1);
                break;
            case BTN_EV_BOTH_SHORT:
                set_variant((uint8_t)(settings.variant[settings.effect] + 1));
                break;
            case BTN_EV_BOTH_LONG:
                ui_mode = UI_SELECT;
                select_candidate = settings.effect;
                select_last_ms = now_ms();
                led_blink_code_repeat(select_candidate + 1);
                stack_i2c_report_event(EVENT_SELECT_START, fx_table[select_candidate]->display);
                break;
            default:
                break;
        }
        return;
    }

    // UI_SELECT
    switch (e) {
        case BTN_EV_MINUS:
            select_candidate = (uint8_t)((select_candidate + fx_count - 1) % fx_count);
            break;
        case BTN_EV_PLUS:
            select_candidate = (uint8_t)((select_candidate + 1) % fx_count);
            break;
        case BTN_EV_BOTH_SHORT:
            select_last_ms = 0;  // confirm now
            return;
        default:
            return;
    }
    select_last_ms = now_ms();
    led_blink_code_repeat(select_candidate + 1);
    stack_i2c_report_event(EVENT_SELECT_STEP, fx_table[select_candidate]->display);
}

static void poll_select_timeout(void) {
    if (ui_mode == UI_SELECT && now_ms() - select_last_ms >= SELECT_CONFIRM_MS) {
        ui_mode = UI_NORMAL;
        set_effect(select_candidate);
    }
}

// ---------------------------------------------------------------- stack bus
static void poll_stack_commands(void) {
    float bpm;
    bool sync;
    if (stack_i2c_take_tempo(&bpm, &sync)) {
        tempo_bpm = bpm;
        tempo_sync = sync;
        update_controls_from_knobs();
        fx_engine_set_controls(&ctl);
    }
    uint8_t v;
    if (stack_i2c_take_write(REG_EFFECT, &v) && v >= 1) {
        set_effect((uint8_t)(v - 1));
    }
    if (stack_i2c_take_write(REG_VARIANT, &v)) {
        set_variant(v);
    }
    if (stack_i2c_take_write(REG_DIVISION, &v) && v < fx_division_count) {
        settings.division[settings.effect] = v;
        settings_changed(&settings);
        update_controls_from_knobs();
        fx_engine_set_controls(&ctl);
        publish_selection();
    }
}

static void update_status(void) {
    audio_stats_t st;
    audio_get_stats(&st);
    static uint32_t last_blocks;
    bool running = st.blocks != last_blocks;
    last_blocks = st.blocks;

    uint8_t status = 0;
    if (codec_ok) {
        status |= STATUS_CODEC_OK;
    }
    if (running) {
        status |= STATUS_AUDIO_RUNNING;
    }
    if (ui_mode == UI_SELECT) {
        status |= STATUS_SELECTING;
    }
    bool tempo_on = tempo_sync && tempo_bpm >= 20.0f;
    if (tempo_on) {
        status |= STATUS_TEMPO;
    }
    stack_i2c_set_status(status);
    stack_i2c_set_load((uint8_t)(st.load_pct > 255 ? 255 : st.load_pct));
    stack_i2c_set_knobs(ctl.knob);

    if (!codec_ok || !running) {
        led_set_normal(LED_FAULT, 0.0f);
    } else {
        led_set_normal(tempo_on ? LED_NORMAL_TEMPO : LED_NORMAL_ON, tempo_bpm);
    }
}

// ---------------------------------------------------------------- main
int main(void) {
    stdio_uart_init_full(uart0, 115200, PIN_UART_TX, -1);
    printf("\nDSP brick firmware %d.%d, %lu MHz\n", FW_VERSION_MAJOR, FW_VERSION_MINOR,
           (unsigned long)(clock_get_hz(clk_sys) / 1000000u));

    led_init();
    controls_init();
    stack_i2c_init();
    settings_load(&settings);
    if (settings.effect >= fx_count) {
        settings.effect = 0;
    }

    // 12 MHz master clock to the codec straight from the crystal (GPOUT0), then the codec
    clock_gpio_init(PIN_I2S_MCLK, CLOCKS_CLK_GPOUT0_CTRL_AUXSRC_VALUE_XOSC_CLKSRC, 1);
    sleep_ms(5);
    codec_ok = es8388_init();
    printf("codec %s\n", codec_ok ? "ok" : "NOT FOUND");

    dsp_tables_init();
    fx_engine_init(arena, ARENA_WORDS);
    fx_engine_set_wait_hook(wait_1ms);
    load_current_effect();

    multicore_launch_core1(core1_main);
    while (!core1_ready) {
        tight_loop_contents();
    }
    led_blink_code(settings.effect + 1);

    uint32_t next_tick = now_ms();
    uint32_t last_print = next_tick;
    while (true) {
        controls_poll_1ms();
        led_poll_1ms();
        stack_i2c_poll_1ms();
        settings_poll_1ms();

        button_event_t e;
        while ((e = controls_next_event()) != BTN_EV_NONE) {
            handle_button(e);
        }
        poll_select_timeout();
        poll_stack_commands();

        if (controls_knobs_changed()) {
            update_controls_from_knobs();
            fx_engine_set_controls(&ctl);
        }

        uint32_t now = now_ms();
        if (now - last_print >= STATUS_PRINT_MS) {
            last_print = now;
            update_status();
            audio_stats_t st;
            audio_get_stats(&st);
            printf("blocks %lu overruns %lu load %lu%% (max %lu%%) bpm %.1f pos %u\n", (unsigned long)st.blocks,
                   (unsigned long)st.overruns, (unsigned long)st.load_pct, (unsigned long)st.load_max_pct,
                   (double)tempo_bpm, stack_i2c_position());
            audio_stats_reset_max();
        } else if ((now & 63u) == 0) {
            update_status();
        }

        next_tick++;
        int32_t wait = (int32_t)(next_tick - now_ms());
        if (wait > 0) {
            sleep_ms((uint32_t)wait);
        } else if (wait < -50) {
            next_tick = now_ms();  // fell behind (effect load, flash save): resynchronise
        }
    }
}
