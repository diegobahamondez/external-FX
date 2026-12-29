// Control brick: display and encoder. See ui.h.

#include "ui.h"

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "bus.h"
#include "display.h"
#include "fx.h"
#include "gfx.h"
#include "input.h"
#include "master.h"
#include "master_fx.h"
#include "bigmem.h"
#include "bypass.h"

#define FRAME_MS 33
#define POPUP_MS 1200
#define MENU_IDLE_MS 20000
#define LONG_PRESS_MS 600
#define FAST_TURN_MS 25  // detents closer than this nudge by 1 BPM (TAP held)

// ---- colours
#define C_BG RGB565(0, 0, 0)
#define C_FG RGB565(235, 235, 235)
#define C_DIM RGB565(110, 110, 118)
#define C_PANEL RGB565(26, 26, 32)
#define C_AUTO RGB565(40, 210, 90)
#define C_SYNC RGB565(245, 205, 40)
#define C_RED RGB565(235, 45, 40)
#define C_ORANGE RGB565(255, 140, 20)
#define C_BLUE RGB565(70, 150, 255)
#define C_SELECT RGB565(40, 70, 120)

// ---- layout
#define STATUS_H 28
#define BPM_Y 28
#define BPM_H 100
#define MASTER_Y 128
#define MASTER_BOX_H 54
#define STACK_Y 182
#define STACK_H 58
#define ROW_H 32
#define ROWS 6
#define FOOTER_Y (STATUS_H + ROWS * ROW_H)

typedef enum { SCREEN_HOME, SCREEN_MENU } screen_t;

static screen_t screen = SCREEN_HOME;
static push_gesture_t push;
static uint32_t now_ms;
static uint32_t last_frame_ms;
static uint32_t last_enc_ms;
static bool redraw_all = true;

static char sig_status[64], sig_bpm[48], sig_master[128], sig_stack[160];
static float shown_bpm = -1.0f;

static struct {
    char title[24];
    char text[24];
    uint16_t colour;
    uint32_t until_ms;
    bool active;
} popup;

// ================================================================ menu model
typedef enum { PG_ROOT = 0, PG_MASTER, PG_TEMPO, PG_DISPLAY, PG_STACK, PG_BRICK, PG_INFO } page_t;
typedef enum { K_SUB = 0, K_VALUE, K_ACTION, K_INFO } item_kind_t;
typedef enum {
    V_NONE = 0,
    V_MTYPE, V_MVAR, V_MDIV, V_MKNOB,
    V_RANGE, V_AUTO, V_SYNC, V_TEMPO,
    V_BRIGHT, V_ROTATE,
    V_DSP_EFFECT, V_DSP_VAR, V_DSP_DIV, V_PT_DIV,
    A_BACK, A_RESCAN,
} item_id_t;

typedef struct {
    char label[24];
    char value[20];
    uint8_t kind;
    uint8_t id;   // item_id_t, or the page for K_SUB
    int8_t arg;
} item_t;

#define MAX_ITEMS 16
#define MAX_DEPTH 4
static struct {
    uint8_t page;
    int8_t arg;
    int8_t cursor;
    int8_t scroll;
} nav[MAX_DEPTH];
static int depth;
static bool editing;
static uint32_t menu_touch_ms;
static bool menu_dirty;
static uint32_t menu_live_ms;

static item_t *add(item_t *it, int *n, item_kind_t kind, uint8_t id, int arg, const char *label) {
    item_t *x = &it[(*n)++];
    memset(x, 0, sizeof(*x));
    x->kind = (uint8_t)kind;
    x->id = id;
    x->arg = (int8_t)arg;
    snprintf(x->label, sizeof(x->label), "%s", label);
    return x;
}

static const char *on_off(bool b) {
    return b ? "On" : "Off";
}

static const char *kind_name(brick_kind_t k) {
    switch (k) {
        case BRICK_DSP:
            return "DSP";
        case BRICK_ECHO:
            return "Echo";
        case BRICK_DELAY:
            return "Delay";
        case BRICK_UNKNOWN:
            return "Unknown";
        default:
            return "-";
    }
}

static int build(page_t page, int arg, item_t *it) {
    int n = 0;
    item_t *x;
    const stack_info_t *st = bus_stack();
    settings_t *s = &app.set;
    switch (page) {
        case PG_ROOT:
            add(it, &n, K_SUB, PG_MASTER, 0, "Master effect");
            add(it, &n, K_SUB, PG_STACK, 0, "Bricks");
            add(it, &n, K_SUB, PG_TEMPO, 0, "Tempo");
            add(it, &n, K_SUB, PG_DISPLAY, 0, "Display");
            add(it, &n, K_SUB, PG_INFO, 0, "Info");
            add(it, &n, K_ACTION, A_BACK, 0, "Close");
            break;
        case PG_MASTER: {
            int t = s->master_type;
            x = add(it, &n, K_VALUE, V_MTYPE, 0, "Effect");
            snprintf(x->value, sizeof(x->value), "%s", master_name(t));
            if (t > 0) {
                master_fx_settings_t *f = &s->fx[t - 1];
                x = add(it, &n, K_VALUE, V_MVAR, 0, "Variant");
                snprintf(x->value, sizeof(x->value), "%s", master_variant_name(t, f->variant));
                x = add(it, &n, K_VALUE, V_MDIV, 0, t == 2 ? "Sweep" : (t == 3 ? "Slice" : "Division"));
                master_division_text(t, f->division, x->value, sizeof(x->value));
                for (int k = 0; k < MASTER_KNOBS; k++) {
                    bool on_panel = k == master_panel_knob[0] || k == master_panel_knob[1] ||
                                    k == master_panel_knob[2];
                    // LEVEL, FEEDBACK / DECAY and TONE belong to the panel knobs: shown, not edited
                    x = add(it, &n, on_panel ? K_INFO : K_VALUE, on_panel ? V_NONE : V_MKNOB, k,
                            master_knob_name(t, k));
                    snprintf(x->value, sizeof(x->value), on_panel ? "%u %% knob" : "%u %%", f->knob[k]);
                }
            }
            add(it, &n, K_ACTION, A_BACK, 0, "Back");
            break;
        }
        case PG_TEMPO:
            x = add(it, &n, K_VALUE, V_TEMPO, 0, "Tempo");
            snprintf(x->value, sizeof(x->value), "%.1f", (double)app.tempo.bpm);
            x = add(it, &n, K_VALUE, V_RANGE, 0, "Detect range");
            snprintf(x->value, sizeof(x->value), "%s", bpm_ranges[s->bpm_range].name);
            x = add(it, &n, K_VALUE, V_AUTO, 0, "AUTO detect");
            snprintf(x->value, sizeof(x->value), "%s", on_off(s->auto_on));
            x = add(it, &n, K_VALUE, V_SYNC, 0, "SYNC bricks");
            snprintf(x->value, sizeof(x->value), "%s", on_off(s->sync_on));
            add(it, &n, K_ACTION, A_BACK, 0, "Back");
            break;
        case PG_DISPLAY:
            x = add(it, &n, K_VALUE, V_BRIGHT, 0, "Brightness");
            snprintf(x->value, sizeof(x->value), "%u %%", s->brightness);
            x = add(it, &n, K_VALUE, V_ROTATE, 0, "Rotate 180");
            snprintf(x->value, sizeof(x->value), "%s", on_off(s->rotate180));
            add(it, &n, K_ACTION, A_BACK, 0, "Back");
            break;
        case PG_STACK:
            for (int p = 1; p <= BUS_POSITIONS; p++) {
                const brick_t *b = &st->brick[p];
                if (b->kind == BRICK_NONE) {
                    continue;
                }
                char label[24];
                snprintf(label, sizeof(label), "%d  %s", p, kind_name(b->kind));
                x = add(it, &n, K_SUB, PG_BRICK, p, label);
                snprintf(x->value, sizeof(x->value), "%s", b->name);
            }
            add(it, &n, K_ACTION, A_RESCAN, 0, "Rescan stack");
            add(it, &n, K_ACTION, A_BACK, 0, "Back");
            break;
        case PG_BRICK: {
            const brick_t *b = &st->brick[arg];
            if (b->kind == BRICK_DSP) {
                x = add(it, &n, K_VALUE, V_DSP_EFFECT, arg, "Effect");
                snprintf(x->value, sizeof(x->value), "%u %s", b->effect, b->name);
                x = add(it, &n, K_VALUE, V_DSP_VAR, arg, "Variant");
                snprintf(x->value, sizeof(x->value), "%u", b->variant);
                x = add(it, &n, K_VALUE, V_DSP_DIV, arg, "Division");
                division_text(b->division, x->value, sizeof(x->value));
                x = add(it, &n, K_INFO, V_NONE, arg, "Firmware / load");
                snprintf(x->value, sizeof(x->value), "%u.%u  %u %%", b->fw_major, b->fw_minor, b->load);
            } else if (b->kind == BRICK_ECHO || b->kind == BRICK_DELAY) {
                int type = b->kind == BRICK_ECHO ? 0 : 1;
                x = add(it, &n, K_VALUE, V_PT_DIV, arg, "Division");
                division_text(s->pt_division[type], x->value, sizeof(x->value));
                x = add(it, &n, K_INFO, V_NONE, arg, "Delay / target");
                if (b->servo.state == PT_SERVO_FAULT) {
                    snprintf(x->value, sizeof(x->value), "no clock");
                } else {
                    snprintf(x->value, sizeof(x->value), "%.0f / %.0f ms", (double)b->servo.measured_ms,
                             (double)b->servo.target_ms);
                }
            } else {
                x = add(it, &n, K_INFO, V_NONE, arg, "No bus answer");
            }
            add(it, &n, K_ACTION, A_BACK, 0, "Back");
            break;
        }
        case PG_INFO:
            x = add(it, &n, K_INFO, V_NONE, 0, "Firmware");
            snprintf(x->value, sizeof(x->value), "%d.%d", FW_VERSION_MAJOR, FW_VERSION_MINOR);
            x = add(it, &n, K_INFO, V_NONE, 0, "Codec / audio");
            snprintf(x->value, sizeof(x->value), "%s / %s", app.codec_ok ? "ok" : "FAIL",
                     app.audio_running ? "run" : "no clock");
            x = add(it, &n, K_INFO, V_NONE, 0, "Core 1 load");
            snprintf(x->value, sizeof(x->value), "%lu %% (max %lu)", (unsigned long)app.audio.load_pct,
                     (unsigned long)app.audio.load_max_pct);
            x = add(it, &n, K_INFO, V_NONE, 0, "Relay");
            snprintf(x->value, sizeof(x->value), "%s", app.relay_on ? "stack" : bypass_state_name(app.bypass_state));
            x = add(it, &n, K_INFO, V_NONE, 0, "12 V / resets");
            snprintf(x->value, sizeof(x->value), "%s / wd %lu", app.power_ok ? "ok" : "LOW",
                     (unsigned long)app.watchdog_resets);
            x = add(it, &n, K_INFO, V_NONE, 0, "USB");
            snprintf(x->value, sizeof(x->value), "%s", app.usb_console ? "console" : (app.usb_vbus ? "host" : "-"));
            x = add(it, &n, K_INFO, V_NONE, 0, "PSRAM");
            snprintf(x->value, sizeof(x->value), "%s%s", app.psram_status ? app.psram_status : "-",
                     bigmem_busy() ? " in use" : "");
            x = add(it, &n, K_INFO, V_NONE, 0, "Overruns");
            snprintf(x->value, sizeof(x->value), "%lu", (unsigned long)app.audio.overruns);
            x = add(it, &n, K_INFO, V_NONE, 0, "Ladder / BTN");
            snprintf(x->value, sizeof(x->value), "%u / %u", st->ladder_raw, st->btn_raw);
            x = add(it, &n, K_INFO, V_NONE, 0, "I2C errors");
            snprintf(x->value, sizeof(x->value), "%lu", (unsigned long)st->i2c_errors);
            x = add(it, &n, K_INFO, V_NONE, 0, "Detector");
            snprintf(x->value, sizeof(x->value), "%.1f c%.2f", (double)app.det.bpm, (double)app.det.confidence);
            x = add(it, &n, K_INFO, V_NONE, 0, "BPM samples lost");
            snprintf(x->value, sizeof(x->value), "%lu", (unsigned long)app.bpm_lost);
            add(it, &n, K_ACTION, A_BACK, 0, "Back");
            break;
    }
    return n;
}

static const char *page_title(page_t p, int arg) {
    static char buf[24];
    switch (p) {
        case PG_MASTER:
            return "MASTER EFFECT";
        case PG_TEMPO:
            return "TEMPO";
        case PG_DISPLAY:
            return "DISPLAY";
        case PG_STACK:
            return "BRICKS";
        case PG_BRICK:
            snprintf(buf, sizeof(buf), "BRICK %d", arg);
            return buf;
        case PG_INFO:
            return "INFO";
        default:
            return "MENU";
    }
}

static int clampi(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static void change(uint8_t id, int arg, int delta) {
    settings_t *s = &app.set;
    const stack_info_t *st = bus_stack();
    int t = s->master_type;
    master_fx_settings_t *f = t > 0 ? &s->fx[t - 1] : NULL;
    switch (id) {
        case V_MTYPE:
            s->master_type = (uint8_t)((t + delta + MASTER_FX_COUNT + 1) % (MASTER_FX_COUNT + 1));
            break;
        case V_MVAR:
            if (f) {
                int nv = master_variant_count(t);
                f->variant = (uint8_t)((f->variant + delta + nv) % nv);
            }
            break;
        case V_MDIV:
            if (f) {
                int last = master_fx_division_count((uint8_t)(t - 1)) - 1;
                f->division = (uint8_t)clampi(f->division + delta, 0, last);
            }
            break;
        case V_MKNOB:
            if (f) {
                f->knob[arg] = (uint8_t)clampi(f->knob[arg] + 2 * delta, 0, 100);
            }
            break;
        case V_RANGE:
            s->bpm_range = (uint8_t)((s->bpm_range + delta + BPM_RANGE_COUNT) % BPM_RANGE_COUNT);
            break;
        case V_AUTO:
            app_toggle_auto();
            return;
        case V_SYNC:
            app_toggle_sync();
            return;
        case V_TEMPO:
            app_nudge(0.1f * (float)delta);
            return;
        case V_BRIGHT:
            s->brightness = (uint8_t)clampi(s->brightness + 5 * delta, 10, 100);
            break;
        case V_ROTATE:
            s->rotate180 = !s->rotate180;
            redraw_all = true;
            break;
        case V_DSP_EFFECT:
            bus_dsp_write(arg, 0x06, (uint8_t)clampi(st->brick[arg].effect + delta, 1, 16));
            return;
        case V_DSP_VAR:
            bus_dsp_write(arg, 0x07, (uint8_t)clampi(st->brick[arg].variant + delta, 0, 7));
            return;
        case V_DSP_DIV:
            bus_dsp_write(arg, 0x08, (uint8_t)clampi(st->brick[arg].division + delta, 0, fx_division_count - 1));
            return;
        case V_PT_DIV:
            app_pt_division(st->brick[arg].kind == BRICK_ECHO ? 0 : 1, delta);
            return;
        default:
            return;
    }
    app_settings_changed();
}

static void menu_open(void) {
    screen = SCREEN_MENU;
    depth = 0;
    nav[0].page = PG_ROOT;
    nav[0].arg = 0;
    nav[0].cursor = 0;
    nav[0].scroll = 0;
    editing = false;
    menu_touch_ms = now_ms;
    redraw_all = true;
}

static void menu_close(void) {
    screen = SCREEN_HOME;
    editing = false;
    redraw_all = true;
}

static void menu_back(void) {
    if (editing) {
        editing = false;
    } else if (depth > 0) {
        depth--;
    } else {
        menu_close();
    }
    menu_dirty = true;
}

static void menu_step(int delta) {
    item_t items[MAX_ITEMS];
    int n = build((page_t)nav[depth].page, nav[depth].arg, items);
    if (editing) {
        change(items[nav[depth].cursor].id, items[nav[depth].cursor].arg, delta);
    } else {
        nav[depth].cursor = (int8_t)clampi(nav[depth].cursor + delta, 0, n - 1);
        if (nav[depth].cursor < nav[depth].scroll) {
            nav[depth].scroll = nav[depth].cursor;
        }
        if (nav[depth].cursor >= nav[depth].scroll + ROWS) {
            nav[depth].scroll = (int8_t)(nav[depth].cursor - ROWS + 1);
        }
    }
    menu_dirty = true;
}

static void menu_click(void) {
    item_t items[MAX_ITEMS];
    int n = build((page_t)nav[depth].page, nav[depth].arg, items);
    if (nav[depth].cursor >= n) {
        nav[depth].cursor = (int8_t)(n - 1);
    }
    item_t *x = &items[nav[depth].cursor];
    switch (x->kind) {
        case K_SUB:
            if (depth + 1 < MAX_DEPTH) {
                depth++;
                nav[depth].page = x->id;
                nav[depth].arg = x->arg;
                nav[depth].cursor = 0;
                nav[depth].scroll = 0;
            }
            break;
        case K_VALUE:
            if (x->id == V_AUTO || x->id == V_SYNC || x->id == V_ROTATE) {
                change(x->id, x->arg, 1);  // toggles: a click is enough
            } else {
                editing = !editing;
            }
            break;
        case K_ACTION:
            if (x->id == A_RESCAN) {
                app_rescan();
                menu_close();
                return;
            }
            menu_back();
            break;
        default:
            break;
    }
    menu_dirty = true;
}

// ================================================================ input
void ui_input(const input_event_t *e) {
    now_ms = app.now_ms;
    if (e->kind == IN_KEY_DOWN || e->kind == IN_KEY_UP) {
        if (e->key != KEY_ENC) {
            return;
        }
        push_event_t pe = push_gesture_edge(&push, e->kind == IN_KEY_DOWN, now_ms);
        if (pe == PUSH_EV_CLICK) {
            if (screen == SCREEN_MENU) {
                menu_touch_ms = now_ms;
                menu_click();
            } else if (app.set.master_type == 0) {
                ui_popup("MASTER OFF", "push + turn: effect", C_DIM);
            } else {
                // CTL-015: FX ON switches the effect; a click only shows the state
                ui_popup(master_name(app.set.master_type), master_engaged() ? "ON  (FX ON: off)" : "OFF  (FX ON: on)",
                         C_ORANGE);
            }
        }
        return;
    }
    if (e->kind != IN_ENC_STEP) {
        return;
    }
    bool push_turn = push_gesture_turn(&push);
    uint32_t dt = now_ms - last_enc_ms;
    last_enc_ms = now_ms;
    if (screen == SCREEN_MENU) {
        menu_touch_ms = now_ms;
        menu_step(e->delta);
        return;
    }
    if (app.tap_held) {
        app_nudge((dt < FAST_TURN_MS ? 1.0f : 0.1f) * (float)e->delta);
        return;
    }
    char txt[24];
    int t = app.set.master_type;
    if (push_turn) {
        // push + turn: the master effect (OFF, ECHO, FILTER, REPEAT, REVERB)
        t = clampi(t + e->delta, 0, MASTER_FX_COUNT);
        if (t != app.set.master_type) {
            app.set.master_type = (uint8_t)t;
            app_settings_changed();
        }
        if (t == 0) {
            snprintf(txt, sizeof(txt), "OFF");
        } else {
            snprintf(txt, sizeof(txt), "%s  %s", master_name(t), master_variant_name(t, app.set.fx[t - 1].variant));
        }
        ui_popup("MASTER EFFECT", txt, C_ORANGE);
        return;
    }
    if (t == 0) {
        ui_popup("MASTER OFF", "push + turn: effect", C_DIM);
        return;
    }
    // turn: the beat division (for the filter the sweep, for the repeat the slice)
    master_fx_settings_t *f = &app.set.fx[t - 1];
    int d = clampi(f->division + e->delta, 0, master_fx_division_count((uint8_t)(t - 1)) - 1);
    if (d != f->division) {
        f->division = (uint8_t)d;
        app_settings_changed();
    }
    char title[24];
    snprintf(title, sizeof(title), "%s  %s", master_name(t), t == 2 ? "SWEEP" : (t == 3 ? "SLICE" : "DIVISION"));
    master_division_text(t, f->division, txt, sizeof(txt));
    ui_popup(title, txt, C_ORANGE);
}

void ui_popup(const char *title, const char *text, uint16_t colour) {
    snprintf(popup.title, sizeof(popup.title), "%s", title);
    snprintf(popup.text, sizeof(popup.text), "%s", text);
    popup.colour = colour;
    popup.until_ms = now_ms + POPUP_MS;
    popup.active = true;
}

void ui_bus_event(const bus_event_t *e) {
    now_ms = app.now_ms;
    const stack_info_t *st = bus_stack();
    char title[24];
    if (e->kind == BUS_EV_DSP) {
        snprintf(title, sizeof(title), "BRICK %u  %s", e->position, st->brick[e->position].name);
        ui_popup(title, e->text, C_BLUE);
    } else if (e->kind == BUS_EV_PT_DIV) {
        const brick_t *b = &st->brick[e->position];
        if (b->kind == BRICK_ECHO || b->kind == BRICK_DELAY) {
            int type = b->kind == BRICK_ECHO ? 0 : 1;
            app_pt_division(type, e->plus ? 1 : -1);
            char txt[16];
            division_text(app.set.pt_division[type], txt, sizeof(txt));
            snprintf(title, sizeof(title), "BRICK %u  %s", e->position, kind_name(b->kind));
            ui_popup(title, txt, C_ORANGE);
        } else {
            snprintf(title, sizeof(title), "BRICK %u", e->position);
            ui_popup(title, e->plus ? "DIV+" : "DIV-", C_DIM);
        }
    }
}

// ================================================================ drawing: home
static void pill(canvas_t *c, int x, int y, const char *label, uint16_t colour, int state) {
    int w = gfx_text_width(&font_small, label) + 16;
    if (state == 1) {
        gfx_fill(c, x, y, w, 20, colour);
        gfx_text(c, &font_small, x + w / 2, y + 1, ALIGN_CENTRE, label, C_BG, colour);
    } else {
        gfx_frame(c, x, y, w, 20, 2, state == 2 ? colour : C_DIM);
        gfx_text(c, &font_small, x + w / 2, y + 1, ALIGN_CENTRE, label, state == 2 ? colour : C_DIM, C_BG);
    }
}

static int beat_index(float *frac) {
    if (app.tempo.bpm <= 0.0f) {
        *frac = 0.0f;
        return -1;
    }
    int64_t k = tempo_beat_at(&app.tempo, app.now_us, frac);
    return (int)(((k % 4) + 4) % 4);
}

typedef struct {
    int beat;
    bool flash;
} status_arg_t;

static const char *warning_text(void) {
    const stack_info_t *st = bus_stack();
    if (app.bypass_state == BYPASS_FAULT) {
        return "FAULT: BYPASS";
    }
    if (!app.power_ok && app.ready) {
        return "POWER LOW";
    }
    if (st->ladder == LADDER_NO_END_CAP) {
        return "NO END CAP";
    }
    if (!app.codec_ok) {
        return "CODEC ERROR";
    }
    if (!app.audio_running) {
        return "NO AUDIO CLOCK";
    }
    return "";
}

static void draw_status(canvas_t *c, void *arg) {
    status_arg_t *a = (status_arg_t *)arg;
    int auto_state = !app.set.auto_on ? 0 : ((app.det.locked && app.tempo.src == TEMPO_SRC_AUTO) ? 1 : 2);
    pill(c, 4, 4, "AUTO", C_AUTO, auto_state);
    pill(c, 64, 4, "SYNC", C_SYNC, app.set.sync_on ? 1 : 0);
    const char *w = warning_text();
    if (*w) {
        gfx_text(c, &font_small, 182, 6, ALIGN_CENTRE, w, C_RED, C_BG);
    }
    for (int i = 0; i < 4; i++) {
        int x = 246 + i * 18;
        uint16_t col = C_PANEL;
        if (a->beat == i) {
            col = a->flash ? (i == 0 ? C_RED : C_FG) : C_DIM;
        }
        gfx_fill(c, x, 8, 12, 12, col);
    }
}

static void draw_bpm(canvas_t *c, void *arg) {
    (void)arg;
    char txt[16];
    if (app.tempo.bpm > 0.0f) {
        snprintf(txt, sizeof(txt), "%.1f", (double)shown_bpm);
    } else {
        snprintf(txt, sizeof(txt), "---.-");
    }
    // digits' box in font_big: from glyph '0'
    const font_glyph_t *g0 = &font_big.glyphs['0' - font_big.first];
    int top = BPM_Y + (BPM_H - g0->h) / 2 - g0->y_off;
    gfx_text(c, &font_big, 252, top, ALIGN_RIGHT, txt, C_FG, C_BG);
    gfx_text(c, &font_small, 262, BPM_Y + 22, ALIGN_LEFT, "BPM", C_DIM, C_BG);
    const char *src = tempo_source_name(app.tempo.src);
    uint16_t col = C_FG;
    if (app.tempo.src == TEMPO_SRC_AUTO) {
        col = C_AUTO;
    } else if (app.tempo.src == TEMPO_SRC_HOLD) {
        col = C_SYNC;
        if (app.det.signal) {
            src = "SEARCH";
        }
    }
    gfx_text(c, &font_small, 262, BPM_Y + 58, ALIGN_LEFT, src, col, C_BG);
}

static void draw_master(canvas_t *c, void *arg) {
    (void)arg;
    gfx_fill(c, 0, MASTER_Y, DISP_W, MASTER_BOX_H, C_PANEL);
    if (popup.active) {
        gfx_frame(c, 2, MASTER_Y + 1, DISP_W - 4, MASTER_BOX_H - 2, 2, popup.colour);
        gfx_text(c, &font_small, 12, MASTER_Y + 5, ALIGN_LEFT, popup.title, popup.colour, C_PANEL);
        gfx_text(c, &font_medium, 12, MASTER_Y + 24, ALIGN_LEFT, popup.text, C_FG, C_PANEL);
        return;
    }
    int t = app.set.master_type;
    char line[40];
    if (t == 0) {
        gfx_text(c, &font_medium, 12, MASTER_Y + 4, ALIGN_LEFT, "MASTER OFF", C_DIM, C_PANEL);
        return;
    }
    const master_fx_settings_t *f = &app.set.fx[t - 1];
    char div[16];
    master_division_text(t, f->division, div, sizeof(div));
    snprintf(line, sizeof(line), "%s  %s", master_name(t), div);
    gfx_text(c, &font_medium, 12, MASTER_Y + 4, ALIGN_LEFT, line, C_FG, C_PANEL);
    int vx = 12 + gfx_text_width(&font_medium, line) + 10;
    gfx_text(c, &font_small, vx, MASTER_Y + 8, ALIGN_LEFT, master_variant_name(t, f->variant), C_DIM, C_PANEL);
    bool on = master_engaged();
    int pw = 48;
    if (on) {
        gfx_fill(c, DISP_W - pw - 8, MASTER_Y + 6, pw, 22, C_ORANGE);
        gfx_text(c, &font_small, DISP_W - pw / 2 - 8, MASTER_Y + 8, ALIGN_CENTRE, "ON", C_BG, C_ORANGE);
    } else {
        gfx_frame(c, DISP_W - pw - 8, MASTER_Y + 6, pw, 22, 2, C_DIM);
        gfx_text(c, &font_small, DISP_W - pw / 2 - 8, MASTER_Y + 8, ALIGN_CENTRE, "OFF", C_DIM, C_PANEL);
    }
    // the three panel knobs, in panel order (LEVEL, FEEDBACK / DECAY, TONE)
    for (int i = 0; i < 3; i++) {
        int k = master_panel_knob[i];
        int x0 = 12 + i * 104;
        const char *name = master_knob_short(t, k);
        gfx_text(c, &font_small, x0, MASTER_Y + 32, ALIGN_LEFT, name, C_DIM, C_PANEL);
        int bx = x0 + 44, bw = 50;
        gfx_frame(c, bx, MASTER_Y + 35, bw, 12, 1, C_DIM);
        gfx_fill(c, bx + 2, MASTER_Y + 37, (bw - 4) * f->knob[k] / 100, 8, on ? C_ORANGE : C_FG);
    }
}

static void brick_sub(const brick_t *b, char *out, size_t n) {
    out[0] = 0;
    if (b->kind == BRICK_DSP) {
        division_text(b->division, out, n);
    } else if (b->kind == BRICK_ECHO || b->kind == BRICK_DELAY) {
        division_text(app.set.pt_division[b->kind == BRICK_ECHO ? 0 : 1], out, n);
    }
}

static void draw_stack(canvas_t *c, void *arg) {
    (void)arg;
    const stack_info_t *st = bus_stack();
    if (st->ladder == LADDER_NO_END_CAP || st->ladder == LADDER_TOO_MANY) {
        gfx_fill(c, 4, STACK_Y + 4, DISP_W - 8, STACK_H - 8, C_RED);
        gfx_text(c, &font_medium, DISP_W / 2, STACK_Y + 8, ALIGN_CENTRE,
                 st->ladder == LADDER_NO_END_CAP ? "NO END CAP" : "TOO MANY BRICKS", C_FG, C_RED);
        gfx_text(c, &font_small, DISP_W / 2, STACK_Y + 32, ALIGN_CENTRE,
                 st->ladder == LADDER_NO_END_CAP ? "FX OUT is silent: plug in the end cap" : "5 effect bricks at most",
                 C_FG, C_RED);
        return;
    }
    for (int p = 1; p <= BUS_POSITIONS; p++) {
        const brick_t *b = &st->brick[p];
        int x = 4 + (p - 1) * 63;
        int y = STACK_Y + 2;
        int w = 59, h = STACK_H - 4;
        if (b->kind == BRICK_NONE) {
            if (p == st->positions + 1) {
                gfx_text(c, &font_small, x + w / 2, y + 18, ALIGN_CENTRE, "END", C_DIM, C_BG);
            }
            continue;
        }
        uint16_t col = b->kind == BRICK_DSP ? C_BLUE : (b->kind == BRICK_UNKNOWN ? C_DIM : C_ORANGE);
        if (!b->online && b->kind != BRICK_UNKNOWN) {
            col = C_RED;
        }
        gfx_frame(c, x, y, w, h, 2, col);
        char num[4];
        snprintf(num, sizeof(num), "%d", p);
        gfx_text(c, &font_small, x + 5, y + 2, ALIGN_LEFT, num, col, C_BG);
        // four bold capitals (ECHO) are wider than a box: smaller type for those
        const font_t *nf = gfx_text_width(&font_medium, b->name) <= w - 8 ? &font_medium : &font_small;
        gfx_text(c, nf, x + w / 2, y + (nf == &font_medium ? 12 : 15), ALIGN_CENTRE, b->name, C_FG, C_BG);
        char sub[16];
        brick_sub(b, sub, sizeof(sub));
        gfx_text(c, &font_small, x + w / 2, y + 36, ALIGN_CENTRE, sub, C_DIM, C_BG);
    }
}

static bool changed(char *sig, size_t n, const char *now) {
    if (strncmp(sig, now, n - 1) == 0 && !redraw_all) {
        return false;
    }
    size_t len = strlen(now);
    if (len > n - 1) {
        len = n - 1;
    }
    memcpy(sig, now, len);
    sig[len] = 0;
    return true;
}

static void draw_home(void) {
    char s[160];

    // tempo shown with hysteresis: AUTO tracking moves it by hundredths, the display should not flicker
    if (app.tempo.bpm > 0.0f && (shown_bpm < 0.0f || app.tempo.bpm - shown_bpm > 0.07f || shown_bpm - app.tempo.bpm > 0.07f)) {
        shown_bpm = app.tempo.bpm;
    }

    status_arg_t sa;
    float frac = 0.0f;
    sa.beat = beat_index(&frac);
    sa.flash = frac < 0.15f;
    snprintf(s, sizeof(s), "%d%d%d%d|%d|%d|%s|%d", app.set.auto_on, app.det.locked, app.tempo.src, app.set.sync_on,
             sa.beat, sa.flash, warning_text(), bus_stack()->ladder);
    if (changed(sig_status, sizeof(sig_status), s)) {
        gfx_region(0, 0, DISP_W, STATUS_H, C_BG, draw_status, &sa);
    }

    snprintf(s, sizeof(s), "%.1f|%d|%d", (double)shown_bpm, app.tempo.src, app.det.signal);
    if (changed(sig_bpm, sizeof(sig_bpm), s)) {
        gfx_region(0, BPM_Y, DISP_W, BPM_H, C_BG, draw_bpm, NULL);
    }

    int t = app.set.master_type;
    const master_fx_settings_t *f = &app.set.fx[t > 0 ? t - 1 : 0];
    snprintf(s, sizeof(s), "%d|%d|%d,%d,%d|%d|%d|%d|%s|%s", t, f->division, f->knob[0], f->knob[1], f->knob[2],
             f->variant, master_engaged(), popup.active, popup.title, popup.text);
    if (changed(sig_master, sizeof(sig_master), s)) {
        gfx_region(0, MASTER_Y, DISP_W, MASTER_BOX_H, C_BG, draw_master, NULL);
    }

    const stack_info_t *st = bus_stack();
    int o = snprintf(s, sizeof(s), "%d|%d|", st->ladder, st->positions);
    for (int p = 1; p <= BUS_POSITIONS && o < (int)sizeof(s) - 20; p++) {
        char sub[16];
        brick_sub(&st->brick[p], sub, sizeof(sub));
        o += snprintf(s + o, sizeof(s) - (size_t)o, "%d%s%d%s,", st->brick[p].kind, st->brick[p].name,
                      st->brick[p].online, sub);
    }
    if (changed(sig_stack, sizeof(sig_stack), s)) {
        gfx_region(0, STACK_Y, DISP_W, STACK_H, C_BG, draw_stack, NULL);
    }
    redraw_all = false;
}

// ================================================================ drawing: menu
typedef struct {
    item_t items[MAX_ITEMS];
    int n;
} menu_arg_t;

static void draw_menu_title(canvas_t *c, void *arg) {
    (void)arg;
    gfx_fill(c, 0, 0, DISP_W, STATUS_H, C_PANEL);
    gfx_text(c, &font_medium, 10, 2, ALIGN_LEFT, page_title((page_t)nav[depth].page, nav[depth].arg), C_FG, C_PANEL);
}

static void draw_menu_rows(canvas_t *c, void *arg) {
    menu_arg_t *m = (menu_arg_t *)arg;
    int scroll = nav[depth].scroll;
    for (int r = 0; r < ROWS; r++) {
        int i = scroll + r;
        if (i >= m->n) {
            break;
        }
        const item_t *x = &m->items[i];
        int y = STATUS_H + r * ROW_H;
        bool sel = i == nav[depth].cursor;
        uint16_t bg = sel ? C_SELECT : C_BG;
        if (sel) {
            gfx_fill(c, 0, y, DISP_W, ROW_H, bg);
        }
        uint16_t fg = x->kind == K_INFO ? C_DIM : C_FG;
        gfx_text(c, &font_medium, 10, y + 4, ALIGN_LEFT, x->label, fg, bg);
        if (x->kind == K_SUB) {
            gfx_text(c, &font_medium, DISP_W - 10, y + 4, ALIGN_RIGHT, ">", C_DIM, bg);
            if (x->value[0]) {
                gfx_text(c, &font_small, DISP_W - 28, y + 8, ALIGN_RIGHT, x->value, C_DIM, bg);
            }
        } else if (x->value[0]) {
            bool ed = sel && editing;
            if (ed) {
                int w = gfx_text_width(&font_medium, x->value) + 12;
                gfx_fill(c, DISP_W - 4 - w, y + 3, w, ROW_H - 6, C_ORANGE);
                gfx_text(c, &font_medium, DISP_W - 10, y + 4, ALIGN_RIGHT, x->value, C_BG, C_ORANGE);
            } else {
                gfx_text(c, &font_medium, DISP_W - 10, y + 4, ALIGN_RIGHT, x->value, sel ? C_FG : C_SYNC, bg);
            }
        }
    }
}

static void draw_menu_footer(canvas_t *c, void *arg) {
    (void)arg;
    gfx_text(c, &font_small, DISP_W / 2, FOOTER_Y + 2, ALIGN_CENTRE,
             editing ? "turn: change   click: done" : "turn: move   click: select   hold: back", C_DIM, C_BG);
}

static void draw_menu(void) {
    static menu_arg_t m;
    if (redraw_all) {
        gfx_region(0, 0, DISP_W, STATUS_H, C_BG, draw_menu_title, NULL);
        gfx_region(0, FOOTER_Y, DISP_W, DISP_H - FOOTER_Y, C_BG, draw_menu_footer, NULL);
    }
    m.n = build((page_t)nav[depth].page, nav[depth].arg, m.items);
    if (nav[depth].cursor >= m.n) {
        nav[depth].cursor = (int8_t)(m.n - 1);
    }
    gfx_region(0, STATUS_H, DISP_W, ROWS * ROW_H, C_BG, draw_menu_rows, &m);
    static bool was_editing;
    static int was_depth;
    if (was_editing != editing || was_depth != depth) {
        gfx_region(0, 0, DISP_W, STATUS_H, C_BG, draw_menu_title, NULL);
        gfx_region(0, FOOTER_Y, DISP_W, DISP_H - FOOTER_Y, C_BG, draw_menu_footer, NULL);
        was_editing = editing;
        was_depth = depth;
    }
    redraw_all = false;
    menu_dirty = false;
}

// ================================================================ boot, poll
static char boot_lines[6][40];
static int boot_n;

static void draw_boot(canvas_t *c, void *arg) {
    (void)arg;
    gfx_text(c, &font_medium, DISP_W / 2, 40, ALIGN_CENTRE, "external-FX", C_FG, C_BG);
    char v[32];
    snprintf(v, sizeof(v), "control brick  %d.%d", FW_VERSION_MAJOR, FW_VERSION_MINOR);
    gfx_text(c, &font_small, DISP_W / 2, 68, ALIGN_CENTRE, v, C_DIM, C_BG);
    for (int i = 0; i < boot_n; i++) {
        gfx_text(c, &font_small, 20, 110 + i * 20, ALIGN_LEFT, boot_lines[i], C_FG, C_BG);
    }
}

void ui_boot_message(const char *line) {
    if (boot_n == 6) {
        memmove(boot_lines[0], boot_lines[1], sizeof(boot_lines[0]) * 5);
        boot_n = 5;
    }
    snprintf(boot_lines[boot_n++], sizeof(boot_lines[0]), "%s", line);
    gfx_region(0, 0, DISP_W, DISP_H, C_BG, draw_boot, NULL);
    display_wait();
}

void ui_init(void) {
    push_gesture_init(&push, LONG_PRESS_MS);
    redraw_all = true;
}

void ui_poll(uint32_t now) {
    now_ms = now;
    if (push_gesture_poll(&push, now_ms) == PUSH_EV_LONG) {
        if (screen == SCREEN_HOME) {
            menu_open();
        } else {
            menu_touch_ms = now_ms;
            menu_back();
        }
    }
    if (popup.active && (int32_t)(now_ms - popup.until_ms) >= 0) {
        popup.active = false;
    }
    if (screen == SCREEN_MENU && now_ms - menu_touch_ms > MENU_IDLE_MS) {
        menu_close();
    }
    if (now_ms - last_frame_ms < FRAME_MS) {
        return;
    }
    last_frame_ms = now_ms;
    if (screen == SCREEN_HOME) {
        draw_home();
    } else {
        // live values (info, servo, tempo) refresh at 4 Hz; input redraws at once
        if (menu_dirty || redraw_all || now_ms - menu_live_ms >= 250) {
            menu_live_ms = now_ms;
            draw_menu();
        }
    }
}
