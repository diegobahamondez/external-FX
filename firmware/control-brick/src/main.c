// Control brick firmware: RP2350B (kicad/control, schematic rev 0.8). Design: docs/design/control-firmware.md.
//
// Core 1: the master effect only (audio.c: I2S DMA interrupt -> fx_engine_process), everything in RAM.
// Core 0: this file. A cooperative loop without blocking waits, fed by the 2 kHz sampler interrupt:
//   BPM_ENV samples -> detector -> tempo         LADDER / BTN -> bus (stack size, DIV buttons)
//   TAP / SYNC / AUTO -> tempo and bus           encoder -> ui (division, menu; nudge with TAP held)
//   FX ON -> master effect on / off (LED)         K1 bypass relay, PWR_OK, watchdog (power.c); USB (usb.c)
//   knobs -> master effect level, feedback / decay, tone (ADR-015)
//   bus_poll: tempo to the bricks, DSP-brick events, PT2399 delay servo
//   beat clock -> core 1 (transport)             LEDs, display, settings
//
// Fail-safe (AUD-007): the dry passes RET -> FX OUT in analog whatever this firmware does.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "audio.h"
#include "bigmem.h"
#include "board.h"
#include "bpm_detect.h"
#include "bus.h"
#include "display.h"
#include "es8388.h"
#include "fx.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "input.h"
#include "master.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "power.h"
#include "psram.h"
#include "sampler.h"
#include "settings.h"
#include "tempo.h"
#include "ui.h"
#include "usb.h"

// 176 kB of SRAM delay memory shared by the master effects (largest: echo 173 kB; the beat repeat records into
// the PSRAM and takes 173 kB of this only when the PSRAM is missing)
#define ARENA_WORDS 90112
#define BUS_TEMPO_EVERY_MS 20
#define TRANSPORT_EVERY_MS 5
#define LOG_EVERY_MS 5000
#define BEAT_LED_FRACTION 0.12f

app_t app;

static int16_t arena[ARENA_WORDS];
static bpm_detect_t det;
static uint32_t det_base;      // sampler index of the detector's sample 0
static uint32_t bpm_consumed;  // samples taken from the sampler so far
static volatile bool core1_ready;

static knob_filter_t knob_filter[PANEL_KNOBS];
static tempo_t tempo_before_tap;  // TAP pressed: the tempo as it was, in case the press starts a nudge
static bool tap_turned;

static uint8_t applied_range = 0xFF;
static uint8_t applied_rotate = 0xFF;
static uint32_t applied_changes;
static float applied_bpm;

// ---------------------------------------------------------------- core 1
static void core1_main(void) {
    audio_start();  // flash code, but it runs before any settings save (core 0 waits for core1_ready)
    core1_ready = true;
    while (true) {
        __wfi();
    }
}

// ---------------------------------------------------------------- actions (app.h)
static void save_tempo_if_user_set(void) {
    if (app.tempo.changes == applied_changes) {
        return;
    }
    applied_changes = app.tempo.changes;
    bool changed = false;
    if (app.tempo.src == TEMPO_SRC_TAP || app.tempo.src == TEMPO_SRC_MANUAL) {
        uint16_t x10 = (uint16_t)lrintf(app.tempo.bpm * 10.0f);
        if (x10 != app.set.bpm_x10) {
            app.set.bpm_x10 = x10;
            changed = true;
        }
    }
    if ((app.set.auto_on != 0) != app.tempo.auto_on) {
        app.set.auto_on = app.tempo.auto_on;  // a tap or a nudge turned AUTO off
        changed = true;
    }
    if (changed) {
        settings_changed(&app.set);
    }
}

// The panel knobs are the truth for the effect's LEVEL, FEEDBACK / DECAY and TONE: they are copied into the
// selected effect's settings whenever anything changes, so switching effects keeps what the knobs show.
static void apply_panel_knobs(void) {
    int t = app.set.master_type;
    if (!app.knobs_valid || t == 0) {
        return;
    }
    for (int i = 0; i < PANEL_KNOBS; i++) {
        app.set.fx[t - 1].knob[master_panel_knob[i]] = app.knob[i];
    }
}

void app_settings_changed(void) {
    apply_panel_knobs();
    master_apply(&app.set, app.tempo.bpm);
    applied_bpm = app.tempo.bpm;
    display_backlight(app.set.brightness);
    if (applied_rotate != app.set.rotate180) {
        applied_rotate = app.set.rotate180;
        display_set_rotation(app.set.rotate180);
    }
    if (applied_range != app.set.bpm_range) {
        applied_range = app.set.bpm_range;
        bpm_init(&det, &bpm_ranges[app.set.bpm_range]);
        det_base = bpm_consumed;
    }
    bus_set_tempo(app.tempo.bpm, app.set.sync_on);
    settings_changed(&app.set);
}

void app_toggle_engaged(void) {
    if (app.set.master_type == 0) {
        ui_popup("MASTER OFF", "push + turn: effect", RGB565(140, 140, 140));
        return;
    }
    master_set_engaged(!master_engaged());
}

void app_toggle_sync(void) {
    app.set.sync_on = !app.set.sync_on;
    bus_set_tempo(app.tempo.bpm, app.set.sync_on);
    settings_changed(&app.set);
    ui_popup("SYNC", app.set.sync_on ? "bricks follow the tempo" : "bricks run free", RGB565(245, 205, 40));
}

void app_toggle_auto(void) {
    tempo_set_auto(&app.tempo, !app.tempo.auto_on);
    app.set.auto_on = app.tempo.auto_on;
    settings_changed(&app.set);
    ui_popup("AUTO", app.tempo.auto_on ? "tempo detection on" : "tempo detection off", RGB565(40, 210, 90));
}

void app_nudge(float delta_bpm) {
    if (app.tap_held && !tap_turned) {
        // the press that started this nudge was not a tap: undo it (phase, tap sequence, AUTO)
        tap_turned = true;
        uint32_t changes = app.tempo.changes;
        app.tempo = tempo_before_tap;
        app.tempo.changes = changes + 1u;
    }
    tempo_nudge(&app.tempo, delta_bpm, app.now_us);
}

void app_rescan(void) {
    ui_popup("BRICKS", "scanning...", RGB565(70, 150, 255));
    ui_poll(app.now_ms + 1000);  // show it before the blocking scan
    bus_discover();
    bus_set_tempo(app.tempo.bpm, app.set.sync_on);
    ui_popup("BRICKS", "scan done", RGB565(70, 150, 255));
}

void app_pt_division(int type, int step) {
    int d = app.set.pt_division[type] + step;
    if (d < 1) {
        d = 1;
    }
    if (d >= fx_division_count) {
        d = fx_division_count - 1;
    }
    app.set.pt_division[type] = (uint8_t)d;
    bus_set_pt_division(type, (uint8_t)d);
    settings_changed(&app.set);
}

// ---------------------------------------------------------------- inputs
static void handle_input(const input_event_t *e) {
    if (e->kind == IN_KEY_DOWN) {
        switch (e->key) {
            case KEY_TAP:
                tempo_before_tap = app.tempo;
                app.tap_held = true;
                tap_turned = false;
                tempo_tap(&app.tempo, e->t_us);
                return;
            case KEY_SYNC:
                app_toggle_sync();
                return;
            case KEY_AUTO:
                app_toggle_auto();
                return;
            case KEY_FX:
                app_toggle_engaged();  // CTL-015: the encoder click no longer does this
                return;
            default:
                break;
        }
    } else if (e->kind == IN_KEY_UP && e->key == KEY_TAP) {
        app.tap_held = false;
        return;
    }
    ui_input(e);
}

static void read_knobs(void) {
    uint16_t adc[PANEL_KNOBS];
    if (!sampler_knobs(adc)) {
        return;
    }
    int moved = -1;
    for (int i = 0; i < PANEL_KNOBS; i++) {
        bool first = !knob_filter[i].started;
        if (knob_filter_feed(&knob_filter[i], adc[i])) {
            app.knob[i] = knob_filter[i].out;
            if (!first) {
                moved = i;
            }
        }
    }
    bool first_set = !app.knobs_valid;
    app.knobs_valid = true;
    if (moved < 0 && !first_set) {
        return;
    }
    // not saved to flash: the knobs are read again at power-up
    apply_panel_knobs();
    master_apply(&app.set, app.tempo.bpm);
    if (moved >= 0) {
        int t = app.set.master_type;
        char txt[24];
        snprintf(txt, sizeof(txt), "%s %u %%", master_knob_name(t > 0 ? t : 1, master_panel_knob[moved]),
                 app.knob[moved]);
        ui_popup(t > 0 ? master_name(t) : "MASTER OFF", txt, RGB565(255, 140, 20));
    }
}

static void run_detector(void) {
    uint16_t v;
    while (sampler_next_bpm(&v)) {
        bpm_consumed++;
        if (!bpm_feed(&det, v)) {
            continue;
        }
        app.det = *bpm_result(&det);
        // detector sample index -> time, from the sampler's clock (500 us per sample)
        uint32_t head;
        int64_t t_head;
        sampler_bpm_clock(&head, &t_head);
        uint32_t global = det_base + app.det.beat_sample;
        int64_t beat_us = t_head - (int64_t)(head - 1u - global) * (1000000 / BPM_ADC_HZ);
        tempo_detector(&app.tempo, &app.det, beat_us, app.now_us);
    }
    app.bpm_lost = sampler_bpm_lost();
}

static void update_leds(void) {
    float frac = 0.0f;
    if (app.tempo.bpm > 0.0f) {
        tempo_beat_at(&app.tempo, app.now_us, &frac);
    }
    gpio_put(PIN_LED_BEAT, app.tempo.bpm > 0.0f && frac < BEAT_LED_FRACTION);
    gpio_put(PIN_LED_SYNC, app.set.sync_on);
    bool locked = app.det.locked && app.tempo.src == TEMPO_SRC_AUTO;
    bool blink = ((app.now_ms / 250) & 1u) != 0;  // AUTO on but searching or holding: 2 Hz
    gpio_put(PIN_LED_AUTO, app.tempo.auto_on && (locked || blink));
    gpio_put(PIN_LED_FX, master_engaged());
}

static bool end_cap_present(void) {
    int n = bus_stack()->ladder;
    return n >= 0 || n == LADDER_TOO_MANY;  // not floating, and not unknown (LADDER_BETWEEN before it settles)
}

static void update_power(void) {
    power_poll(app.now_ms, app.ready, end_cap_present());
    const bypass_t *bp = power_bypass();
    app.relay_on = bypass_relay(bp);
    app.bypass_state = (uint8_t)bp->state;
    app.power_ok = !power_failing();
}

void app_print_status(void) {
    const bypass_t *bp = power_bypass();
    printf("firmware %d.%d | relay %s (%s, %lu switches) | PWR_OK %s, %lu falls%s | watchdog resets %lu\n",
           FW_VERSION_MAJOR, FW_VERSION_MINOR, app.relay_on ? "ON" : "off", bypass_state_name(bp->state),
           (unsigned long)bp->switches, power_ok() ? "high" : "LOW", (unsigned long)power_fail_count(),
           power_fail_saved() ? "" : " (last power-fail save FAILED)", (unsigned long)app.watchdog_resets);
    printf("master %s %s | bpm %.2f %s | stack %d | codec %s, audio %s, load %lu%% | PSRAM %s | settings %s\n",
           master_name(app.set.master_type), master_engaged() ? "ON" : "off", (double)app.tempo.bpm,
           tempo_source_name(app.tempo.src), bus_stack()->ladder, app.codec_ok ? "ok" : "FAIL",
           app.audio_running ? "running" : "no clock", (unsigned long)app.audio.load_pct, app.psram_status,
           settings_dirty() ? "pending" : "saved");
}

// ---------------------------------------------------------------- main
int main(void) {
    // K1 stays released (bypass) until the start-up is done and the conditions of logic/bypass.c hold
    power_init();
    app.watchdog_resets = power_watchdog_resets();

    stdio_uart_init_full(LOG_UART, 115200, PIN_UART_TX, -1);
    usb_init();
    printf("\ncontrol brick firmware %d.%d, %lu MHz\n", FW_VERSION_MAJOR, FW_VERSION_MINOR,
           (unsigned long)(clock_get_hz(clk_sys) / 1000000u));
    if (app.watchdog_resets) {
        printf("watchdog reset (%lu in a row)%s\n", (unsigned long)app.watchdog_resets,
               app.watchdog_resets >= POWER_FAULT_RESETS ? ": relay held in bypass until power is cycled" : "");
    }

    const uint led_pins[] = {PIN_LED_BEAT, PIN_LED_SYNC, PIN_LED_AUTO, PIN_LED_FX};
    for (unsigned i = 0; i < 4; i++) {
        gpio_init(led_pins[i]);
        gpio_set_dir(led_pins[i], GPIO_OUT);
        gpio_put(led_pins[i], 1);  // lamp test until the stack is scanned
    }

    // before the master effect: the beat repeat takes its memory from it (fx/bigmem.h)
    psram_init();
    app.psram_status = psram_status();

    settings_load(&app.set);
    display_init(app.set.rotate180);
    applied_rotate = app.set.rotate180;
    display_backlight(app.set.brightness);
    ui_init();
    ui_boot_message("starting");
    {
        char line[40];
        snprintf(line, sizeof(line), "PSRAM %s", app.psram_status);
        ui_boot_message(line);
    }

    sampler_start();
    bus_init(app.set.sync_on);  // SEL lines low, SYNC_OFF as saved: the boot-time "SEL high" ends here

    // 12 MHz master clock to the codec straight from the crystal (GPOUT0), then the codec
    clock_gpio_init(PIN_I2S_MCLK, CLOCKS_CLK_GPOUT0_CTRL_AUXSRC_VALUE_XOSC_CLKSRC, 1);
    sleep_ms(5);
    app.codec_ok = es8388_init();
    printf("codec %s\n", app.codec_ok ? "ok" : "NOT FOUND");
    ui_boot_message(app.codec_ok ? "codec ok" : "codec NOT FOUND: dry only");

    tempo_init(&app.tempo, (float)app.set.bpm_x10 / 10.0f, app.set.auto_on);
    applied_changes = app.tempo.changes;
    master_init(arena, ARENA_WORDS, &app.set, app.tempo.bpm);
    applied_bpm = app.tempo.bpm;

    multicore_launch_core1(core1_main);
    absolute_time_t until = make_timeout_time_ms(500);
    while (!core1_ready && !time_reached(until)) {
        tight_loop_contents();
    }

    ui_boot_message("scanning the stack");
    bus_discover();
    const stack_info_t *st = bus_stack();
    char line[40];
    if (st->ladder == LADDER_NO_END_CAP) {
        snprintf(line, sizeof(line), "no end cap");
    } else {
        snprintf(line, sizeof(line), "%d brick%s", st->positions, st->positions == 1 ? "" : "s");
    }
    ui_boot_message(line);

    for (int i = 0; i < PANEL_KNOBS; i++) {
        knob_filter_init(&knob_filter[i]);
    }

    applied_range = app.set.bpm_range;
    bpm_init(&det, &bpm_ranges[app.set.bpm_range]);
    det_base = bpm_consumed;
    {
        uint16_t v;
        while (sampler_next_bpm(&v)) {
            bpm_consumed++;  // drop what piled up during the start-up
            det_base = bpm_consumed;
        }
    }
    bus_set_tempo(app.tempo.bpm, app.set.sync_on);

    // codec configured, audio core started, stack scanned: K1 may close once bypass.c's conditions hold
    app.ready = true;
    power_watchdog_start();

    uint32_t last_bus_tempo = 0, last_transport = 0, last_log = 0;
    while (true) {
        app.now_us = (int64_t)time_us_64();
        app.now_ms = (uint32_t)(app.now_us / 1000);
        update_power();
        usb_poll(app.now_ms);
        app.usb_vbus = usb_vbus();
        app.usb_console = usb_console();

        run_detector();
        uint16_t l, b;
        while (sampler_next_ladder(&l, &b)) {
            bus_ladder_sample(l, b);
        }
        input_event_t e;
        while (sampler_next_event(&e)) {
            handle_input(&e);
        }
        read_knobs();
        bus_event_t be;
        while (bus_next_event(&be)) {
            ui_bus_event(&be);
        }
        if (bus_stack()->rescan_wanted) {
            app_rescan();
        }
        save_tempo_if_user_set();

        if (app.now_ms - last_bus_tempo >= BUS_TEMPO_EVERY_MS) {
            last_bus_tempo = app.now_ms;
            bus_set_tempo(app.tempo.bpm, app.set.sync_on);
            if (fabsf(app.tempo.bpm - applied_bpm) > 0.02f) {
                applied_bpm = app.tempo.bpm;
                master_apply(&app.set, app.tempo.bpm);  // synced times follow the tempo
            }
        }
        bus_poll(app.now_ms);

        if (app.now_ms - last_transport >= TRANSPORT_EVERY_MS) {
            last_transport = app.now_ms;
            master_publish_transport(&app.tempo, app.now_us);
            static uint32_t last_blocks;
            audio_get_stats(&app.audio);
            app.audio_running = app.audio.blocks != last_blocks;
            last_blocks = app.audio.blocks;
        }

        update_leds();
        ui_poll(app.now_ms);
        // a flash write takes the QSPI bus from the PSRAM: not while the beat repeat is using it. Not while the
        // 12 V is failing either: only the power-fail save (one page program) may write then.
        settings_poll(app.now_ms, (bigmem_busy() && app.audio_running) || power_failing());

        if (app.now_ms - last_log >= LOG_EVERY_MS) {
            last_log = app.now_ms;
            printf("bpm %.2f %s det %.2f%s c%.2f | audio %lu blocks, %lu overruns, load %lu%% max %lu%% | ladder %d "
                   "(%u) i2c err %lu lost %lu\n",
                   (double)app.tempo.bpm, tempo_source_name(app.tempo.src), (double)app.det.bpm,
                   app.det.locked ? " locked" : "", (double)app.det.confidence, (unsigned long)app.audio.blocks,
                   (unsigned long)app.audio.overruns, (unsigned long)app.audio.load_pct,
                   (unsigned long)app.audio.load_max_pct, bus_stack()->ladder, bus_stack()->ladder_raw,
                   (unsigned long)bus_stack()->i2c_errors, (unsigned long)app.bpm_lost);
            audio_stats_reset_max();
        }
        sleep_us(200);
    }
}
