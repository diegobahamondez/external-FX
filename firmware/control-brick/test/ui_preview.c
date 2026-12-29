// Renders the firmware's own screens (src/ui.c, src/gfx.c, src/fonts.c, src/master.c) on the PC, with the display,
// the bus and the actions stubbed. Used by test/ui_preview.py to write test/ui_*.png for the design document.
//
// Usage: ui_preview <out_dir>   (writes raw RGB565 frames as <name>.rgb565, 320 x 240, little-endian)

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "bus.h"
#include "display.h"
#include "master.h"
#include "ui.h"

static uint16_t fb[DISP_H][DISP_W];

void display_blit(int x, int y, int w, int h, const uint16_t *pixels) {
    for (int r = 0; r < h; r++) {
        memcpy(&fb[y + r][x], pixels + r * w, (size_t)w * 2);
    }
}
void display_wait(void) {}
void display_set_rotation(bool rotate180) {
    (void)rotate180;
}
void display_backlight(uint8_t percent) {
    (void)percent;
}
bool audio_clock(uint32_t *frame, uint32_t *time_us) {
    (void)frame;
    (void)time_us;
    return false;
}

static stack_info_t stack;
const stack_info_t *bus_stack(void) {
    return &stack;
}
bool bus_dsp_write(int position, uint8_t reg, uint8_t value) {
    (void)position;
    (void)reg;
    (void)value;
    return true;
}

app_t app;
void app_settings_changed(void) {}
void app_toggle_engaged(void) {
    master_set_engaged(!master_engaged());
}
void app_toggle_sync(void) {}
void app_toggle_auto(void) {}
void app_nudge(float d) {  // TAP held + encoder
    app.tempo.bpm += d;
}
void app_rescan(void) {}
void power_watchdog_kick(void) {}  // src/power.c
void app_pt_division(int type, int step) {
    app.set.pt_division[type] = (uint8_t)(app.set.pt_division[type] + step);
}

static const char *out_dir;
static void dump(const char *name) {
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.rgb565", out_dir, name);
    FILE *f = fopen(path, "wb");
    fwrite(fb, sizeof(fb), 1, f);
    fclose(f);
}

static void key(bool down, uint32_t ms) {
    app.now_ms = ms;
    input_event_t e = {down ? IN_KEY_DOWN : IN_KEY_UP, KEY_ENC, 0, (int64_t)ms * 1000};
    ui_input(&e);
}

static void turn(int d, uint32_t ms) {
    app.now_ms = ms;
    input_event_t e = {IN_ENC_STEP, KEY_ENC, (int8_t)d, (int64_t)ms * 1000};
    ui_input(&e);
}

static void frame(uint32_t ms) {
    app.now_ms = ms;
    app.now_us = (int64_t)ms * 1000;
    ui_poll(ms);
}

static void brick(int p, brick_kind_t k, const char *name, uint8_t div) {
    stack.brick[p].kind = k;
    stack.brick[p].online = true;
    snprintf(stack.brick[p].name, sizeof(stack.brick[p].name), "%s", name);
    stack.brick[p].division = div;
    stack.brick[p].effect = 1;
}

int main(int argc, char **argv) {
    out_dir = argc > 1 ? argv[1] : ".";
    static int16_t arena[90112];
    // settings as settings_defaults() makes them (settings.c needs the flash driver)
    app.set.master_type = 1;
    const master_fx_settings_t d[4] = {{0, 11, {60, 55, 45, 50}}, {0, 9, {70, 35, 60, 60}},
                                       {0, 6, {80, 100, 0, 50}}, {1, 6, {55, 50, 60, 30}}};
    memcpy(app.set.fx, d, sizeof(d));
    app.set.auto_on = 1;
    app.set.sync_on = 1;
    app.set.bpm_range = BPM_RANGE_DEFAULT;
    app.set.pt_division[0] = 6;
    app.set.pt_division[1] = 8;
    app.set.brightness = 100;
    tempo_init(&app.tempo, 124.0f, true);
    app.tempo.src = TEMPO_SRC_AUTO;
    app.tempo.anchor_us = 0;
    app.det.locked = true;
    app.det.signal = true;
    app.det.bpm = 124.0f;
    app.codec_ok = true;
    app.audio_running = true;
    master_init(arena, 90112, &app.set, 124.0f);
    master_set_engaged(true);

    stack.ladder = 3;
    stack.positions = 3;
    stack.discovered = true;
    brick(1, BRICK_DSP, "rEv", 6);
    brick(2, BRICK_ECHO, "ECHO", 0);
    brick(3, BRICK_DSP, "dLY", 11);

    ui_init();
    frame(10000);  // 10 s at 124 BPM = beat 20.67: third dot
    dump("ui_home");

    ui_popup("BRICK 2  Echo", "1/8", RGB565(255, 140, 20));
    frame(10100);
    dump("ui_popup");

    stack.ladder = LADDER_NO_END_CAP;
    stack.positions = 0;
    app.tempo.src = TEMPO_SRC_HOLD;
    app.det.locked = false;
    app.det.signal = false;
    master_set_engaged(false);
    frame(12000);
    dump("ui_no_end_cap");
    stack.ladder = 3;
    stack.positions = 3;

    key(true, 13000);
    frame(13700);  // held 0.7 s: menu
    key(false, 13750);
    frame(13800);
    dump("ui_menu");
    key(true, 14000);
    key(false, 14100);  // click: Master effect
    frame(14200);
    turn(1, 14300);
    turn(1, 14400);  // to Division
    key(true, 14500);
    key(false, 14600);  // edit
    frame(14700);
    dump("ui_menu_master");
    key(true, 14800);
    key(false, 14900);  // leave the value

    // 20 s later the menu has closed: a turn of the encoder on the home screen changes the echo's division
    frame(36000);
    turn(1, 36100);
    frame(36150);
    dump("ui_division");
    printf("ok\n");
    return 0;
}
