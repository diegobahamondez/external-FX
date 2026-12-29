// Control brick: the tempo and the beat clock. See tempo.h.

#include "tempo.h"

#include <math.h>
#include <string.h>

#define TAP_RESTART_DEVIATION 0.35  // an interval this far from the sequence's period starts a new sequence
#define TRACK_BAND 0.02f            // detector within 2 %: follow smoothly
#define TRACK_GAIN 0.25f            // per detector result (4 per second): time constant about 1 s
#define PHASE_GAIN 0.25f
#define JUMP_AFTER 3                // results far from the tempo but agreeing among themselves: a new tempo
#define JUMP_AFTER_OCTAVE 8         // ... at about twice or half the tempo: be slower (octave errors)

static float clamp_bpm(float b) {
    if (b < TEMPO_MIN_BPM) {
        return TEMPO_MIN_BPM;
    }
    if (b > TEMPO_MAX_BPM) {
        return TEMPO_MAX_BPM;
    }
    return b;
}

static double period_us_of(float bpm) {
    return 60.0e6 / (double)bpm;
}

void tempo_init(tempo_t *t, float saved_bpm, bool auto_on) {
    memset(t, 0, sizeof(*t));
    t->auto_on = auto_on;
    if (saved_bpm >= TEMPO_MIN_BPM && saved_bpm <= TEMPO_MAX_BPM) {
        t->bpm = saved_bpm;
        t->src = auto_on ? TEMPO_SRC_HOLD : TEMPO_SRC_MANUAL;
    }
}

float tempo_period_us(const tempo_t *t) {
    return t->bpm > 0.0f ? (float)period_us_of(t->bpm) : 0.0f;
}

int64_t tempo_beat_at(const tempo_t *t, int64_t t_us, float *frac) {
    if (t->bpm <= 0.0f) {
        if (frac) {
            *frac = 0.0f;
        }
        return 0;
    }
    double beats = (double)(t_us - t->anchor_us) / period_us_of(t->bpm);
    double whole = floor(beats);
    if (frac) {
        *frac = (float)(beats - whole);
    }
    return (int64_t)whole;
}

// change the tempo keeping the beat count and phase continuous at now_us
static void retime(tempo_t *t, float new_bpm, int64_t now_us) {
    if (t->bpm <= 0.0f) {
        t->bpm = new_bpm;
        t->anchor_us = now_us;
        return;
    }
    double beats = (double)(now_us - t->anchor_us) / period_us_of(t->bpm);
    t->bpm = new_bpm;
    t->anchor_us = now_us - (int64_t)llround(beats * period_us_of(new_bpm));
}

// ---------------------------------------------------------------- TAP
static void restart_taps(tempo_t *t, int64_t now_us) {
    t->taps[0] = now_us;
    t->n_taps = 1;
}

bool tempo_tap(tempo_t *t, int64_t now_us) {
    if (t->n_taps > 0 && now_us - t->taps[t->n_taps - 1] > TEMPO_TAP_TIMEOUT_US) {
        t->n_taps = 0;
    }
    if (t->n_taps >= 2) {
        double period = (double)(t->taps[t->n_taps - 1] - t->taps[0]) / (double)(t->n_taps - 1);
        double interval = (double)(now_us - t->taps[t->n_taps - 1]);
        if (fabs(interval - period) > TAP_RESTART_DEVIATION * period) {
            t->n_taps = 0;
        }
    }
    if (t->n_taps == 0) {
        restart_taps(t, now_us);
        if (t->bpm > 0.0f) {
            // a single tap: this is the beat. Keep the beat count, move the phase.
            float frac = 0.0f;
            int64_t k = tempo_beat_at(t, now_us, &frac);
            if (frac > 0.5f) {
                k++;
            }
            t->anchor_us = now_us - (int64_t)llround((double)k * period_us_of(t->bpm));
            t->changes++;
        }
        return false;
    }
    if (t->n_taps == TEMPO_TAPS) {
        memmove(&t->taps[0], &t->taps[1], sizeof(t->taps[0]) * (TEMPO_TAPS - 1));
        t->n_taps--;
    }
    t->taps[t->n_taps++] = now_us;

    // least-squares line through (i, tap time): slope = period, intercept = time of tap 0
    int n = t->n_taps;
    double si = 0.0, st = 0.0, sii = 0.0, sit = 0.0;
    int64_t base = t->taps[0];
    for (int i = 0; i < n; i++) {
        double ti = (double)(t->taps[i] - base);
        si += i;
        st += ti;
        sii += (double)i * i;
        sit += (double)i * ti;
    }
    double den = n * sii - si * si;
    if (den <= 0.0) {
        return false;
    }
    double slope = (n * sit - si * st) / den;
    double icpt = (st - slope * si) / n;
    if (slope <= 0.0) {
        return false;
    }
    float bpm = (float)(60.0e6 / slope);
    if (bpm < TEMPO_MIN_BPM || bpm > TEMPO_MAX_BPM) {
        return false;
    }
    t->bpm = bpm;
    t->anchor_us = base + (int64_t)llround(icpt);  // beat count 0 = the first tap of the sequence
    t->src = TEMPO_SRC_TAP;
    t->auto_on = false;
    t->disagree = 0;
    t->changes++;
    return true;
}

// ---------------------------------------------------------------- encoder
void tempo_nudge(tempo_t *t, float delta_bpm, int64_t now_us) {
    float base = t->bpm > 0.0f ? t->bpm : 120.0f;
    float b = clamp_bpm(base + delta_bpm);
    b = roundf(b * 10.0f) / 10.0f;  // the encoder works on the displayed 0.1 BPM grid
    retime(t, b, now_us);
    t->src = TEMPO_SRC_MANUAL;
    t->auto_on = false;
    t->disagree = 0;
    t->changes++;
}

void tempo_set_auto(tempo_t *t, bool on) {
    t->auto_on = on;
    t->disagree = 0;
}

// ---------------------------------------------------------------- detector
static int64_t phase_error_us(const tempo_t *t, int64_t beat_us) {
    double p = period_us_of(t->bpm);
    double beats = (double)(beat_us - t->anchor_us) / p;
    double k = floor(beats + 0.5);
    return (int64_t)llround((beats - k) * p);  // -p/2 .. p/2: detector beat minus our nearest beat
}

static bool near_ratio(float a, float b, float ratio) {
    return fabsf(a / b - ratio) < 0.04f * ratio;
}

void tempo_detector(tempo_t *t, const bpm_result_t *r, int64_t beat_us, int64_t now_us) {
    if (!t->auto_on) {
        return;
    }
    if (!r->signal) {
        if (t->src == TEMPO_SRC_AUTO) {
            t->src = TEMPO_SRC_HOLD;  // CTL-005: keep the last tempo running
        }
        t->disagree = 0;
        return;
    }
    if (!r->locked) {
        return;
    }
    float det = clamp_bpm(r->bpm);

    if (t->bpm <= 0.0f || t->src != TEMPO_SRC_AUTO) {
        // first lock, or back from HOLD / TAP / MANUAL with AUTO switched on
        if (t->bpm > 0.0f && fabsf(det - t->bpm) < TRACK_BAND * t->bpm) {
            retime(t, det, now_us);
            t->anchor_us += phase_error_us(t, beat_us);
        } else {
            t->bpm = det;
            t->anchor_us = beat_us;
        }
        t->src = TEMPO_SRC_AUTO;
        t->disagree = 0;
        t->changes++;
        return;
    }

    if (fabsf(det - t->bpm) < TRACK_BAND * t->bpm) {
        retime(t, t->bpm + TRACK_GAIN * (det - t->bpm), now_us);
        t->anchor_us += (int64_t)llround(PHASE_GAIN * (double)phase_error_us(t, beat_us));
        t->disagree = 0;
        return;
    }

    if (t->disagree > 0 && fabsf(det - t->disagree_bpm) < TRACK_BAND * det) {
        t->disagree++;
    } else {
        t->disagree = 1;
        t->disagree_bpm = det;
    }
    int needed = (near_ratio(det, t->bpm, 2.0f) || near_ratio(det, t->bpm, 0.5f)) ? JUMP_AFTER_OCTAVE : JUMP_AFTER;
    if (t->disagree >= needed) {
        t->bpm = det;
        t->anchor_us = beat_us;
        t->disagree = 0;
        t->changes++;
    }
}

const char *tempo_source_name(tempo_source_t s) {
    switch (s) {
        case TEMPO_SRC_MANUAL:
            return "MANUAL";
        case TEMPO_SRC_TAP:
            return "TAP";
        case TEMPO_SRC_AUTO:
            return "AUTO";
        case TEMPO_SRC_HOLD:
            return "HOLD";
        default:
            return "--";
    }
}
