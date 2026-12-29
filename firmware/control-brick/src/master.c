// Control brick: the master effect seen from core 0. See master.h.

#include "master.h"

#include <stdio.h>
#include <string.h>

#include "audio.h"
#include "board.h"
#include "fx.h"
#include "master_fx.h"
#include "pico/time.h"
#include "power.h"
#include "transport.h"

static int loaded = -1;  // fx_table index in the engine
static bool engaged;
static fx_controls_t ctl;

static const char *const names[MASTER_FX_COUNT + 1] = {"OFF", "ECHO", "FILTER", "REPEAT", "REVERB"};
static const char *const knob_names[MASTER_FX_COUNT + 1][MASTER_KNOBS] = {
    {"Level", "-", "-", "-"},
    {"Level", "Tone", "Feedback", "Time (free)"},
    {"Level", "Centre", "Resonance", "Depth"},
    {"Level", "Tone", "Decay", "Time (free)"},
    {"Level", "Tone", "Decay", "Pre-delay (free)"},
};

static const char *const knob_short[MASTER_FX_COUNT + 1][MASTER_KNOBS] = {
    {"LVL", "-", "-", "-"},
    {"LVL", "TONE", "FB", "TIME"},
    {"LVL", "FREQ", "RES", "DEPTH"},
    {"LVL", "TONE", "DECAY", "TIME"},
    {"LVL", "TONE", "DECAY", "PRE"},
};

const uint8_t master_panel_knob[3] = {0, 2, 1};

static void wait_1ms(void) {
    power_watchdog_kick();  // fx_engine_load waits about 80 ms for the fade
    sleep_ms(1);
}

static void controls_from(const settings_t *s, float bpm) {
    int t = s->master_type;
    // OFF keeps the loaded effect (with its own settings) at zero level: no reload, no fade
    int idx = t > 0 ? t - 1 : (loaded >= 0 ? loaded : 0);
    const master_fx_settings_t *f = &s->fx[idx];
    for (int k = 0; k < MASTER_KNOBS; k++) {
        ctl.knob[k] = (float)f->knob[k] / 100.0f;
    }
    if (t == 0) {
        ctl.knob[0] = 0.0f;  // OFF: no wet at all
    }
    ctl.bpm = bpm;
    ctl.division = f->division;
    ctl.variant = f->variant;
}

void master_init(int16_t *arena, uint32_t words, const settings_t *s, float bpm) {
    dsp_tables_init();
    fx_engine_init(arena, words);
    fx_engine_set_wait_hook(wait_1ms);
    master_apply(s, bpm);
}

void master_apply(const settings_t *s, float bpm) {
    controls_from(s, bpm);
    int want = s->master_type > 0 ? s->master_type - 1 : (loaded >= 0 ? loaded : 0);
    static uint8_t loaded_variant = 0xFF;
    if (want != loaded || ctl.variant != loaded_variant) {
        if (!fx_engine_load((uint8_t)want, ctl.variant, &ctl)) {
            printf("master: effect %d does not fit\n", want);
            return;
        }
        loaded = want;
        loaded_variant = ctl.variant;
        printf("master: %s / %s, %lu bytes of delay memory\n", fx_table[want]->name,
               fx_table[want]->variant_name[ctl.variant], (unsigned long)fx_engine_arena_used_bytes());
    } else {
        fx_engine_set_controls(&ctl);
    }
    if (s->master_type == 0) {
        engaged = false;
    }
}

void master_set_engaged(bool on) {
    engaged = on;
}

bool master_engaged(void) {
    return engaged;
}

void master_publish_transport(const tempo_t *t, int64_t now_us) {
    transport_t tr = {0, 0, engaged ? 1u : 0u};
    uint32_t frame = 0, t32 = 0;
    if (t->bpm > 0.0f && audio_clock(&frame, &t32)) {
        // the audio clock's time as 64 bit: it was taken less than a few ms ago
        int64_t t_ref = now_us - (int64_t)(uint32_t)((uint32_t)now_us - t32);
        float frac = 0.0f;
        int64_t beat = tempo_beat_at(t, now_us, &frac);
        double period_us = 60.0e6 / (double)t->bpm;
        int64_t beat_us = now_us - (int64_t)((double)frac * period_us);
        double frames = (double)(beat_us - t_ref) * (double)AUDIO_FS / 1.0e6;
        uint32_t beat_frame = frame + (uint32_t)(int32_t)(frames < 0 ? frames - 0.5 : frames + 0.5);
        double period_frames = period_us * (double)AUDIO_FS / 1.0e6;
        // the latest phrase start, not the latest beat: grids longer than a beat keep their phase (transport.h)
        tr.anchor_frame = transport_phrase_anchor(beat_frame, beat, period_frames);
        tr.period_q8 = (uint32_t)(period_frames * 256.0);
    }
    transport_publish(&tr);
}

const char *master_name(int type) {
    return (type >= 0 && type <= MASTER_FX_COUNT) ? names[type] : "?";
}

const char *master_knob_name(int type, int knob) {
    if (type < 0 || type > MASTER_FX_COUNT || knob < 0 || knob >= MASTER_KNOBS) {
        return "?";
    }
    return knob_names[type][knob];
}

const char *master_knob_short(int type, int knob) {
    if (type < 0 || type > MASTER_FX_COUNT || knob < 0 || knob >= MASTER_KNOBS) {
        return "?";
    }
    return knob_short[type][knob];
}

int master_variant_count(int type) {
    return type >= 1 && type <= MASTER_FX_COUNT ? fx_table[type - 1]->variants : 1;
}

const char *master_variant_name(int type, int variant) {
    if (type < 1 || type > MASTER_FX_COUNT || variant >= fx_table[type - 1]->variants) {
        return "-";
    }
    return fx_table[type - 1]->variant_name[variant];
}

// ICD-3 texts are written for a 7-segment display ("1-8", "8d", "16t"); the IPS display shows them as notes
// (indices after 1/2: the beat repeat's bars, master_fx.h)
void division_text(int division, char *out, size_t n) {
    static const char *const pretty[] = {"FREE", "1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8",  "1/4T",
                                         "1/8.", "1/4",  "1/2T",  "1/4.", "1/2",  "1 BAR", "2 BAR", "4 BAR"};
    _Static_assert(sizeof(pretty) / sizeof(pretty[0]) == 13 + MASTER_BAR_DIVISIONS, "division names");
    if (division < 0 || division >= (int)(sizeof(pretty) / sizeof(pretty[0]))) {
        snprintf(out, n, "?");
        return;
    }
    snprintf(out, n, "%s", pretty[division]);
}

void master_division_text(int type, int division, char *out, size_t n) {
    if (type == 2 && division > 0 && division < fx_division_count) {
        // filter: sweep of the division x 8 beats (fx/fx_filter.c)
        float beats = fx_divisions[division].beats * 8.0f;
        if (beats >= 4.0f) {
            snprintf(out, n, "%g BAR", (double)(beats / 4.0f));
        } else {
            snprintf(out, n, "%g BEAT", (double)beats);
        }
        return;
    }
    division_text(division, out, n);
}
