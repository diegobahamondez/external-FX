// Control brick firmware: host tests of the portable code (logic/, fx/ and the DSP brick's engine).
//
//   python firmware/control-brick/test/run_tests.py      (builds this with zig cc and runs it)
//
// Prints one JSON object with every result; run_tests.py checks the limits and draws the BPM plot.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bigmem.h"
#include "bypass.h"
#include "bpm_detect.h"
#include "fx.h"
#include "master_fx.h"
#include "input.h"
#include "ladder.h"
#include "pt_servo.h"
#include "tempo.h"
#include "transport.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static int failures;
static int first_item = 1;

static void item(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#include <stdarg.h>
static void item(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    printf("%s\n  ", first_item ? "" : ",");
    first_item = 0;
    vprintf(fmt, ap);
    va_end(ap);
}

#define CHECK(cond, name)                                    \
    do {                                                     \
        if (!(cond)) {                                       \
            failures++;                                      \
            fprintf(stderr, "FAIL: %s (%s:%d)\n", name, __FILE__, __LINE__); \
        }                                                    \
    } while (0)

// ---------------------------------------------------------------- random
static uint32_t rng = 12345;
static double urand(void) {
    rng = rng * 1664525u + 1013904223u;
    return (double)(rng >> 8) / 16777216.0;
}
static double nrand(void) {
    double u1 = urand() + 1e-12, u2 = urand();
    return sqrt(-2.0 * log(u1)) * cos(2.0 * M_PI * u2);
}

// ================================================================ ladder
static void test_ladder(void) {
    const ladder_params_t *p = &ladder_default_params;
    float min_count_gap = 1e9f, min_btn_gap = 1e9f;
    char levels[512];
    int off = 0;
    for (int n = 0; n <= 6; n++) {
        off += snprintf(levels + off, sizeof(levels) - (size_t)off, "%s%.0f", n ? ", " : "",
                        (double)ladder_expected_count(p, n));
        if (n >= 1 && n <= 5) {
            float g = ladder_expected_count(p, n) - ladder_expected_count(p, n - 1);
            if (g < min_count_gap) {
                min_count_gap = g;
            }
        }
    }
    for (int n = 1; n <= 5; n++) {
        float lv[11];
        int m = 0;
        for (int pos = n; pos >= 1; pos--) {  // from the end cap up
            lv[m++] = ladder_expected_button(p, n, pos, true);
            lv[m++] = ladder_expected_button(p, n, pos, false);
        }
        for (int i = 1; i < m; i++) {
            float g = lv[i] - lv[i - 1];
            if (g < min_btn_gap) {
                min_btn_gap = g;
            }
        }
    }

    // Monte Carlo: 1 % resistors, +-8 counts of ADC error (RP2350 DNL), every count and every button
    int trials = 0, count_errors = 0, button_errors = 0;
    for (int t = 0; t < 2000; t++) {
        for (int n = 0; n <= 5; n++) {
            float rs = p->r_sense * (float)(1.0 + 0.01 * (2.0 * urand() - 1.0));
            float r_low = 0.0f;
            float halves[10];
            for (int i = 0; i < 2 * n; i++) {
                halves[i] = p->r_brick_half * (float)(1.0 + 0.01 * (2.0 * urand() - 1.0));
                r_low += halves[i];
            }
            float c = 4096.0f * r_low / (rs + r_low) + (float)(8.0 * (2.0 * urand() - 1.0));
            if (c < 0) {
                c = 0;
            }
            trials++;
            if (ladder_decode_count(p, (uint16_t)c) != n) {
                count_errors++;
            }
            // buttons: node j from the end cap (halves[0] is nearest the end cap)
            for (int pos = 1; pos <= n; pos++) {
                for (int plus = 0; plus <= 1; plus++) {
                    int j = 2 * (n - pos + 1) - plus;
                    float below = 0.0f;
                    for (int i = 0; i < j; i++) {
                        below += halves[i];
                    }
                    float above = rs + (r_low - below);
                    float eff = below * p->r_btn_load / (below + p->r_btn_load);
                    float b = 4096.0f * eff / (above + eff) + (float)(8.0 * (2.0 * urand() - 1.0));
                    int dp = 0;
                    bool dplus = false;
                    if (!ladder_decode_button(p, n, (uint16_t)b, &dp, &dplus) || dp != pos || dplus != (plus != 0)) {
                        button_errors++;
                    }
                }
            }
        }
    }
    CHECK(ladder_decode_count(p, 4095) == LADDER_NO_END_CAP, "no end cap");
    CHECK(count_errors == 0, "ladder count decode");
    CHECK(button_errors == 0, "ladder button decode");

    // release of a button with the 10 nF / 1 M filter: the level slides down through the lower windows.
    // Sampled at 1 kHz: exactly one press, at the right button, for every button of a 5-brick stack.
    int phantom = 0, missed = 0;
    for (int pos = 1; pos <= 5; pos++) {
        for (int plus = 0; plus <= 1; plus++) {
            ladder_button_filter_t f;
            ladder_button_filter_init(&f, 15, 30);
            float v = 0.0f;
            float target = ladder_expected_button(p, 5, pos, plus != 0);
            int presses = 0, right = 0;
            for (int ms = 0; ms < 400; ms++) {
                bool held = ms >= 50 && ms < 200;
                if (held) {
                    v = target;  // charging through the ladder (a few k x 10 nF): instant at 1 kHz
                } else {
                    v *= expf(-1.0f / 10.0f);  // 1 M x 10 nF = 10 ms
                }
                int dp = 0;
                bool dplus = false;
                if (ladder_button_filter_feed(&f, p, 5, (uint16_t)v, &dp, &dplus)) {
                    presses++;
                    if (dp == pos && dplus == (plus != 0)) {
                        right++;
                    }
                }
            }
            if (presses > right) {
                phantom += presses - right;
            }
            if (right != 1) {
                missed++;
            }
        }
    }
    CHECK(phantom == 0, "BTN phantom presses on release");
    CHECK(missed == 0, "BTN press missed");
    item("\"ladder\": {\"levels_0_6\": [%s], \"min_count_gap\": %.0f, \"min_button_gap\": %.0f, "
         "\"trials\": %d, \"count_errors\": %d, \"button_errors\": %d, \"release_phantoms\": %d, \"missed\": %d}",
         levels, (double)min_count_gap, (double)min_btn_gap, trials, count_errors, button_errors, phantom, missed);
}

// ================================================================ encoder and buttons
static void test_input(void) {
    // 20 detents clockwise then 20 back, with contact bounce at every edge
    static const uint8_t cw[4] = {0, 2, 3, 1};  // AB: 00 -> 10 -> 11 -> 01 (A leads)
    enc_decoder_t e;
    enc_decoder_init(&e, false, false);
    int pos = 0, idx = 0;
    uint8_t state = 0;
    for (int dir = 1; dir >= -1; dir -= 2) {
        for (int step = 0; step < 40; step++) {  // 2 quadrature steps per detent
            idx = (idx + dir + 4) & 3;
            uint8_t next = cw[idx];
            // bounce: flicker between old and new state a few times
            for (int b = 0; b < 3; b++) {
                pos += enc_decoder_feed(&e, (next & 2) != 0, (next & 1) != 0);
                pos += enc_decoder_feed(&e, (state & 2) != 0, (state & 1) != 0);
            }
            state = next;
            for (int s = 0; s < 4; s++) {
                pos += enc_decoder_feed(&e, (state & 2) != 0, (state & 1) != 0);
            }
            if (step == 39 && dir == 1) {
                CHECK(pos == 20, "encoder 20 detents clockwise");
                item("\"encoder_cw\": %d", pos);
            }
        }
    }
    CHECK(pos == 0, "encoder back to 0");
    item("\"encoder_back\": %d", pos);

    push_gesture_t g;
    push_gesture_init(&g, 600);
    int clicks = 0, longs = 0;
    // click
    push_gesture_edge(&g, true, 1000);
    clicks += push_gesture_edge(&g, false, 1200) == PUSH_EV_CLICK;
    // long
    push_gesture_edge(&g, true, 2000);
    for (uint32_t t = 2000; t < 2700; t++) {
        longs += push_gesture_poll(&g, t) == PUSH_EV_LONG;
    }
    clicks += push_gesture_edge(&g, false, 2800) == PUSH_EV_CLICK;
    // push-turn
    push_gesture_edge(&g, true, 3000);
    bool pt = push_gesture_turn(&g);
    for (uint32_t t = 3000; t < 3900; t++) {
        longs += push_gesture_poll(&g, t) == PUSH_EV_LONG;
    }
    clicks += push_gesture_edge(&g, false, 3950) == PUSH_EV_CLICK;
    CHECK(clicks == 1 && longs == 1 && pt, "push gestures");
    item("\"push\": {\"clicks\": %d, \"longs\": %d, \"push_turn\": %s}", clicks, longs, pt ? "true" : "false");

    // knob: at rest with ADC noise (8 LSB rms on 16-sample averages is pessimistic), no flicker
    knob_filter_t k;
    knob_filter_init(&k);
    int rest_changes = -1;  // the first sample always reports
    for (int i = 0; i < 2000; i++) {
        double v = 2047.0 + 8.0 * nrand();
        rest_changes += knob_filter_feed(&k, (uint16_t)v);
    }
    // a full turn in 1 s (42 averages) each way: reaches both ends, every step reported
    int lo = 100, hi = 0, steps = 0;
    for (int dir = 0; dir < 2; dir++) {
        for (int i = 0; i <= 42 + 15; i++) {
            double frac = i > 42 ? 1.0 : (double)i / 42.0;
            double v = (dir == 0 ? frac : 1.0 - frac) * 4095.0 + 4.0 * nrand();
            v = v < 0.0 ? 0.0 : (v > 4095.0 ? 4095.0 : v);
            steps += knob_filter_feed(&k, (uint16_t)v);
            lo = k.out < lo ? k.out : lo;
            hi = k.out > hi ? k.out : hi;
        }
    }
    // a jump from 0 to 60 %: within 1 % after how many averages
    knob_filter_init(&k);
    knob_filter_feed(&k, 40);
    int settle = 0;
    uint16_t target = (uint16_t)(40.0 + 0.6 * (4055.0 - 40.0));
    while (settle < 100 && (k.out < 59 || k.out > 61)) {
        knob_filter_feed(&k, target);
        settle++;
    }
    CHECK(rest_changes == 0, "knob at rest does not flicker");
    CHECK(lo == 0 && hi == 100, "knob reaches 0 and 100");
    CHECK(settle <= 10, "knob settles within 0.25 s");
    item("\"knob\": {\"rest_changes\": %d, \"min\": %d, \"max\": %d, \"steps\": %d, \"settle_averages\": %d}",
         rest_changes, lo, hi, steps, settle);
}

// ================================================================ tap tempo
static void test_tap(void) {
    tempo_t t;
    tempo_init(&t, 0.0f, true);
    double true_bpm = 126.0;
    double period = 60.0e6 / true_bpm;
    int64_t t0 = 5000000;
    float bpm_after[9] = {0};
    for (int i = 0; i < 8; i++) {
        int64_t tap = t0 + (int64_t)(i * period + 12000.0 * (2.0 * urand() - 1.0));  // +-12 ms finger jitter
        tempo_tap(&t, tap);
        bpm_after[i + 1] = t.bpm;
    }
    float err8 = fabsf(t.bpm - (float)true_bpm);
    CHECK(err8 < 0.6f, "tap tempo within 0.6 BPM after 8 taps");
    CHECK(!t.auto_on && t.src == TEMPO_SRC_TAP, "taps turn AUTO off");
    float frac;
    int64_t k = tempo_beat_at(&t, t0 + (int64_t)(4 * period) + 1000, &frac);
    CHECK(k == 4, "beat count from the first tap");
    // a lone tap 3 s later moves the phase only
    float before = t.bpm;
    int64_t lone = t0 + (int64_t)(20 * period) + 60000;
    tempo_tap(&t, lone);
    tempo_beat_at(&t, lone, &frac);
    CHECK(t.bpm == before && (frac < 0.01f || frac > 0.99f), "single tap = phase");
    item("\"tap\": {\"bpm_after_2\": %.2f, \"bpm_after_4\": %.2f, \"bpm_after_8\": %.2f, \"true\": %.1f, "
         "\"single_tap_phase\": %.3f}",
         (double)bpm_after[2], (double)bpm_after[4], (double)bpm_after[8], true_bpm, (double)frac);

    // nudge keeps the phase continuous
    tempo_t n;
    tempo_init(&n, 120.0f, false);
    n.anchor_us = 0;
    float f1, f2;
    int64_t now = 10000000;
    int64_t b1 = tempo_beat_at(&n, now, &f1);
    tempo_nudge(&n, 0.1f, now);
    int64_t b2 = tempo_beat_at(&n, now, &f2);
    CHECK(b1 == b2 && fabsf(f1 - f2) < 1e-3f && fabsf(n.bpm - 120.1f) < 1e-3f, "nudge continuity");
    item("\"nudge\": {\"bpm\": %.2f, \"phase_jump\": %.5f}", (double)n.bpm, (double)fabsf(f1 - f2));
}

// ================================================================ PT2399 servo
static double sim_delay_ms(int code, int increasing) {
    double x = code / 4095.0;
    if (!increasing) {
        x = 1.0 - x;
    }
    return 30.0 + 440.0 * pow(x, 1.6);  // a non-linear, monotonic brick
}

static uint32_t sim_count(double delay_ms, uint32_t gate_us) {
    double f_clk_mhz = 683.21 / delay_ms;
    double edges = f_clk_mhz / 16.0 * gate_us + urand();  // count quantisation, random start phase
    return (uint32_t)edges;
}

static void test_pt_servo(void) {
    int worst_iters = 0;
    double worst_err = 0.0;
    int cases = 0, fails = 0;
    const float bpms[] = {80.0f, 100.0f, 124.0f, 140.0f, 174.0f};
    const int divs[] = {1, 3, 6, 8, 9, 11, 12};
    for (int inc = 0; inc <= 1; inc++) {
        for (unsigned bi = 0; bi < sizeof(bpms) / sizeof(bpms[0]); bi++) {
            for (unsigned di = 0; di < sizeof(divs) / sizeof(divs[0]); di++) {
                pt_servo_t s;
                pt_servo_init(&s);
                uint16_t code = s.code;
                int iters = 0;
                float target = 0.0f;
                for (; iters < 20; iters++) {
                    float ms = pt_delay_ms_from_count(sim_count(sim_delay_ms(code, inc), 20000), 20000);
                    code = pt_servo_measured(&s, ms);
                    if (s.state == PT_SERVO_TRACK && target == 0.0f) {
                        target = pt_target_ms(&s, bpms[bi], fx_divisions[divs[di]].beats);
                        pt_servo_set_target(&s, target);
                        continue;
                    }
                    if (target > 0.0f && s.on_target) {
                        break;
                    }
                }
                double err = fabs(sim_delay_ms(code, inc) - target) / target;
                cases++;
                if (!s.on_target || err > 0.005) {
                    fails++;
                }
                if (iters > worst_iters) {
                    worst_iters = iters;
                }
                if (err > worst_err) {
                    worst_err = err;
                }
            }
        }
    }
    CHECK(fails == 0, "PT servo converges within 0.5 %");
    item("\"pt_servo\": {\"cases\": %d, \"fails\": %d, \"worst_measurements\": %d, \"worst_error_pct\": %.3f}", cases,
         fails, worst_iters + 1, worst_err * 100.0);
}

// ================================================================ BPM detection on synthetic music
#define SYN_FS 16000
#define ADC_DIV (SYN_FS / BPM_ADC_HZ)

typedef struct {
    double b0, b1, b2, a1, a2, z1, z2;
} biquad_t;

static double bq(biquad_t *f, double x) {
    double y = f->b0 * x + f->z1;
    f->z1 = f->b1 * x - f->a1 * y + f->z2;
    f->z2 = f->b2 * x - f->a2 * y;
    return y;
}

static void bq_lowpass2(biquad_t *f, double f0, double q, double fs) {
    double w = 2.0 * M_PI * f0 / fs, c = cos(w), al = sin(w) / (2.0 * q), a0 = 1.0 + al;
    f->b0 = (1.0 - c) / 2.0 / a0;
    f->b1 = (1.0 - c) / a0;
    f->b2 = f->b0;
    f->a1 = -2.0 * c / a0;
    f->a2 = (1.0 - al) / a0;
    f->z1 = f->z2 = 0.0;
}

static void bq_lowpass1(biquad_t *f, double f0, double fs) {
    double k = tan(M_PI * f0 / fs);
    f->b0 = k / (1.0 + k);
    f->b1 = f->b0;
    f->b2 = 0.0;
    f->a1 = (k - 1.0) / (k + 1.0);
    f->a2 = 0.0;
    f->z1 = f->z2 = 0.0;
}

enum { GENRE_HOUSE = 0, GENRE_HIPHOP, GENRE_DNB, GENRE_TECHNO_SPARSE };

typedef struct {
    int genre;
    double bpm;
    double level_dbu;
    double start_s;   // first beat
    double length_s;
    double gap_from, gap_to;  // silence (mixer at Dry), seconds; gap_to <= gap_from: none
    double bpm2, change_s;    // tempo change at change_s (bpm2 > 0)
    int range;                // bpm_ranges index the DJ would choose
} song_t;

// beat time of beat b
static double beat_time(const song_t *s, int b) {
    double p1 = 60.0 / s->bpm;
    if (s->bpm2 <= 0.0) {
        return s->start_s + b * p1;
    }
    int b_change = (int)ceil((s->change_s - s->start_s) / p1);
    if (b < b_change) {
        return s->start_s + b * p1;
    }
    return s->start_s + b_change * p1 + (b - b_change) * 60.0 / s->bpm2;
}

static double *render(const song_t *s, int *n_out) {
    int n = (int)(s->length_s * SYN_FS);
    double *x = calloc((size_t)n, sizeof(double));
    // events: one bar = 4 beats; positions in beats inside a bar
    int beats = (int)(s->length_s * fmax(s->bpm, s->bpm2) / 60.0) + 8;
    for (int b = 0; b < beats; b++) {
        double tb = beat_time(s, b);
        double pb = beat_time(s, b + 1) - tb;
        int in_bar = b % 4;
        double kicks[4];
        int nk = 0;
        double snares[2];
        int ns = 0;
        switch (s->genre) {
            case GENRE_HOUSE:
                kicks[nk++] = 0.0;
                if (in_bar == 1 || in_bar == 3) {
                    snares[ns++] = 0.0;
                }
                break;
            case GENRE_TECHNO_SPARSE:
                if (in_bar != 3 || (b / 4) % 2 == 0) {
                    kicks[nk++] = 0.0;
                }
                break;
            case GENRE_HIPHOP:
                if (in_bar == 0) {
                    kicks[nk++] = 0.0;
                    kicks[nk++] = 0.75;
                }
                if (in_bar == 2) {
                    kicks[nk++] = 0.5;
                }
                if (in_bar == 1 || in_bar == 3) {
                    snares[ns++] = 0.0;
                }
                break;
            case GENRE_DNB:
                if (in_bar == 0) {
                    kicks[nk++] = 0.0;
                }
                if (in_bar == 2) {
                    kicks[nk++] = 0.5;
                }
                if (in_bar == 1 || in_bar == 3) {
                    snares[ns++] = 0.0;
                }
                break;
        }
        for (int k = 0; k < nk; k++) {
            double t0 = tb + kicks[k] * pb;
            int i0 = (int)(t0 * SYN_FS);
            double ph = 0.0;
            for (int i = 0; i < (int)(0.4 * SYN_FS) && i0 + i < n; i++) {
                double t = (double)i / SYN_FS;
                double f = 48.0 + 90.0 * exp(-t / 0.03);
                ph += 2.0 * M_PI * f / SYN_FS;
                if (i0 + i >= 0) {
                    x[i0 + i] += 1.0 * exp(-t / 0.16) * sin(ph);
                }
            }
        }
        for (int k = 0; k < ns; k++) {
            int i0 = (int)((tb + snares[k] * pb) * SYN_FS);
            for (int i = 0; i < (int)(0.25 * SYN_FS) && i0 + i < n; i++) {
                double t = (double)i / SYN_FS;
                if (i0 + i >= 0) {
                    x[i0 + i] += 0.45 * nrand() * exp(-t / 0.07) + 0.35 * sin(2.0 * M_PI * 185.0 * t) * exp(-t / 0.05);
                }
            }
        }
        // bass: house / techno on the off-beat, hip-hop and dnb sustained notes; random notes
        double bass_f = 41.2 * pow(2.0, (double)(int)(urand() * 8.0) / 12.0);
        double b_start = (s->genre == GENRE_HOUSE || s->genre == GENRE_TECHNO_SPARSE) ? 0.5 : 0.0;
        double b_len = (s->genre == GENRE_HOUSE || s->genre == GENRE_TECHNO_SPARSE) ? 0.35 : 1.0;
        int i0 = (int)((tb + b_start * pb) * SYN_FS);
        for (int i = 0; i < (int)(b_len * pb * SYN_FS) && i0 + i < n; i++) {
            double t = (double)i / SYN_FS;
            double v = 0.0;
            for (int h = 1; h <= 6; h++) {
                v += sin(2.0 * M_PI * bass_f * h * t) / h;
            }
            double env = s->genre == GENRE_DNB ? 0.6 : exp(-t / 0.25);
            if (i0 + i >= 0) {
                x[i0 + i] += 0.35 * env * v;
            }
        }
        // hats on the 16ths
        for (int q = 0; q < 4; q++) {
            int h0 = (int)((tb + q * 0.25 * pb) * SYN_FS);
            double last = 0.0;
            for (int i = 0; i < (int)(0.04 * SYN_FS) && h0 + i < n; i++) {
                double w = nrand();
                if (h0 + i >= 0) {
                    x[h0 + i] += 0.15 * (w - last) * exp(-(double)i / SYN_FS / 0.015);
                }
                last = w;
            }
        }
    }
    // pad and noise floor
    for (int i = 0; i < n; i++) {
        double t = (double)i / SYN_FS;
        x[i] += 0.08 * (sin(2 * M_PI * 220 * t) + sin(2 * M_PI * 277.2 * t) + sin(2 * M_PI * 329.6 * t));
    }
    // normalise to the level (RMS over the music), then the silent gap
    double e = 0.0;
    for (int i = 0; i < n; i++) {
        e += x[i] * x[i];
    }
    double rms = sqrt(e / n);
    double g = 0.775 * pow(10.0, s->level_dbu / 20.0) / rms;
    for (int i = 0; i < n; i++) {
        double t = (double)i / SYN_FS;
        x[i] *= g;
        if (s->gap_to > s->gap_from && t >= s->gap_from && t < s->gap_to) {
            x[i] = 0.0;
        }
    }
    *n_out = n;
    return x;
}

// the BPM front end of the control brick: L + R (same signal) x 47 k / 100 k, 47 k || 22 nF pole, Sallen-Key
// 47 k / 47 k, 33 nF / 15 nF, on 1.65 V; the ADC takes every 8th sample (2 kHz), 12 bits, 1.5 counts noise
static uint16_t *front_end(const double *x, int n, int *n_adc) {
    biquad_t p1, sk;
    bq_lowpass1(&p1, 1.0 / (2.0 * M_PI * 47e3 * 22e-9), SYN_FS);
    double f0 = 1.0 / (2.0 * M_PI * 47e3 * sqrt(33e-9 * 15e-9));
    double q = sqrt(33e-9 * 15e-9) * 47e3 / (15e-9 * 94e3);
    bq_lowpass2(&sk, f0, q, SYN_FS);
    int m = n / ADC_DIV;
    uint16_t *adc = calloc((size_t)m, sizeof(uint16_t));
    for (int i = 0, j = 0; i < n; i++) {
        double v = bq(&sk, bq(&p1, 2.0 * 0.47 * x[i]));
        if (i % ADC_DIV == 0 && j < m) {
            double c = 2048.0 + v * 4096.0 / 3.3 + 1.5 * nrand();
            if (c < 0) {
                c = 0;
            }
            if (c > 4095) {
                c = 4095;
            }
            adc[j++] = (uint16_t)lrint(c);
        }
    }
    *n_adc = m;
    return adc;
}

typedef struct {
    double lock_beats;    // beats from the music start to a correct lock (-1: never)
    double final_err;     // mean |BPM error| over the last 10 s while locked
    double octave_ratio;  // last locked estimate / true
    double phase_ms;      // median |beat error| of the tempo module's clock, last 10 s
    double hold_ok;       // gap: tempo kept (HOLD) during silence: 1 / 0
    double relock_beats;  // after the gap
    double follow_s;      // tempo change: seconds to follow within 0.5 %
    double peak_lead_ms;  // unused
} bpm_outcome_t;

static double true_bpm_at(const song_t *s, double t) {
    return (s->bpm2 > 0 && t >= s->change_s) ? s->bpm2 : s->bpm;
}

static FILE *trace;
static char trace_dir[512] = ".";
#if defined(BPM_DEBUG)
extern float bpm_debug_q;
extern float bpm_debug_r[BPM_MAX_LAG + 1];
extern int bpm_debug_max_lag;
#else
static float bpm_debug_q;
#endif

static bpm_outcome_t run_song(const song_t *s, const char *label) {
    int n = 0, m = 0;
    double *x = render(s, &n);
    uint16_t *adc = front_end(x, n, &m);
    free(x);

    static bpm_detect_t d;
    bpm_init(&d, &bpm_ranges[s->range]);
    tempo_t tp;
    tempo_init(&tp, 0.0f, true);

    bpm_outcome_t o = {-1, 0, 0, 0, 0, -1, -1, 0};
    double err_sum = 0;
    int err_n = 0;
    double phase_errs[400];
    int np = 0;
    bool in_gap_hold = true;
    bool gap_seen = false;
    double first_ok = -1.0, relock = -1.0, follow = -1.0;
    for (int i = 0; i < m; i++) {
        if (!bpm_feed(&d, adc[i])) {
            continue;
        }
        double t = (double)(i + 1) / BPM_ADC_HZ;
        int64_t now_us = (int64_t)(t * 1e6);
        const bpm_result_t *r = bpm_result(&d);
        int64_t beat_us = (int64_t)((double)r->beat_sample * 1e6 / BPM_ADC_HZ);
        tempo_detector(&tp, r, beat_us, now_us);
        double tb = true_bpm_at(s, t);
        bool ok = r->locked && fabs(r->bpm - tb) / tb < 0.01;
        if (trace) {
            fprintf(trace, "%s,%.3f,%.3f,%d,%.3f,%.3f,%d,%.3f\n", label, t, (double)r->bpm, r->locked ? 1 : 0,
                    (double)tp.bpm, tb, (int)tp.src, (double)bpm_debug_q);
        }
        bool in_gap = s->gap_to > s->gap_from && t >= s->gap_from && t < s->gap_to;
        bool after_gap = s->gap_to > s->gap_from && t >= s->gap_to;
        if (ok && first_ok < 0 && (s->gap_to <= s->gap_from || t < s->gap_from)) {
            first_ok = t;
        }
        if (in_gap && t > s->gap_from + 1.5) {
            gap_seen = true;
            if (!(tp.src == TEMPO_SRC_HOLD && fabsf(tp.bpm - (float)s->bpm) < 0.01f * (float)s->bpm)) {
                in_gap_hold = false;
            }
        }
        if (after_gap && relock < 0 && r->locked && tp.src == TEMPO_SRC_AUTO && fabs(r->bpm - tb) / tb < 0.01) {
            relock = t - s->gap_to;
        }
        if (s->bpm2 > 0 && t > s->change_s && follow < 0 && fabs(tp.bpm - s->bpm2) / s->bpm2 < 0.005) {
            follow = t - s->change_s;
        }
        if (t > s->length_s - 10.0 && r->locked) {
            err_sum += fabs(r->bpm - tb);
            err_n++;
            o.octave_ratio = r->bpm / tb;
            // the tempo module's beat clock against the true beats: its last beat before t
            if (np < 400 && tp.bpm > 0) {
                float frac = 0.0f;
                tempo_beat_at(&tp, now_us, &frac);
                double cb = t - (double)frac * 60.0 / (double)tp.bpm;
                double best = 1e9;
                for (int b = 0; b < (int)(s->length_s * tb / 60.0) + 4; b++) {
                    double e = cb - beat_time(s, b);
                    if (fabs(e) < fabs(best)) {
                        best = e;
                    }
                }
                phase_errs[np++] = best * 1000.0;
            }
        }
    }
    free(adc);
#if defined(BPM_DEBUG)
    if (trace) {
        char path[600];
        snprintf(path, sizeof(path), "%s_acf_%d_%.0f.csv", trace_dir, s->genre, s->bpm);
        FILE *f = fopen(path, "w");
        if (f) {
            for (int l = 0; l <= bpm_debug_max_lag; l++) {
                fprintf(f, "%d,%.5f\n", l, (double)bpm_debug_r[l]);
            }
            fclose(f);
        }
    }
#endif
    double sp = 60.0 / s->bpm;
    o.lock_beats = first_ok >= 0 ? (first_ok - s->start_s) / sp : -1;
    o.final_err = err_n ? err_sum / err_n : -1;
    // median |phase error|
    for (int i = 0; i < np; i++) {
        phase_errs[i] = fabs(phase_errs[i]);
    }
    for (int i = 0; i < np; i++) {
        for (int j = i + 1; j < np; j++) {
            if (phase_errs[j] < phase_errs[i]) {
                double tmp = phase_errs[i];
                phase_errs[i] = phase_errs[j];
                phase_errs[j] = tmp;
            }
        }
    }
    o.phase_ms = np ? phase_errs[np / 2] : -1;
    o.hold_ok = gap_seen ? (in_gap_hold ? 1 : 0) : -1;
    o.relock_beats = relock >= 0 ? relock / (60.0 / s->bpm) : -1;
    o.follow_s = follow;
    return o;
}

static void test_bpm(const char *trace_path) {
    trace = trace_path ? fopen(trace_path, "w") : NULL;
    if (trace) {
        fprintf(trace, "song,t,det_bpm,locked,tempo_bpm,true_bpm,src,octave_q\n");
    }
    printf("%s\n  \"bpm\": [", first_item ? "" : ",");
    first_item = 0;
    int worst_lock_fail = 0, octave_fail = 0, err_fail = 0, phase_fail = 0;
    const struct {
        int genre;
        double bpm;
        double level;
        int range;
        const char *name;
    } cases[] = {
        {GENRE_HOUSE, 80.0, 0, 1, "house"},        {GENRE_HOUSE, 96.5, 0, 1, "house"},
        {GENRE_HOUSE, 110.0, 0, 1, "house"},       {GENRE_HOUSE, 124.0, 0, 1, "house"},
        {GENRE_HOUSE, 128.0, -10, 1, "house"},     {GENRE_HOUSE, 128.0, -20, 1, "house"},
        {GENRE_HOUSE, 140.0, 0, 1, "house"},       {GENRE_HOUSE, 150.0, 0, 1, "house"},
        {GENRE_HOUSE, 165.0, 0, 2, "house"},       {GENRE_HOUSE, 180.0, 0, 3, "house"},
        {GENRE_TECHNO_SPARSE, 132.0, 0, 1, "techno-sparse"},
        {GENRE_HIPHOP, 88.0, 0, 1, "hiphop"},      {GENRE_HIPHOP, 95.0, -6, 1, "hiphop"},
        {GENRE_HIPHOP, 72.0, 0, 0, "hiphop"},
        {GENRE_DNB, 174.0, 0, 2, "dnb"},           {GENRE_DNB, 172.0, -6, 2, "dnb"},
    };
    int nc = (int)(sizeof(cases) / sizeof(cases[0]));
    for (int c = 0; c < nc; c++) {
        song_t s = {cases[c].genre, cases[c].bpm, cases[c].level, 0.137, 30.0, 0, 0, 0, 0, cases[c].range};
        char label[64];
        snprintf(label, sizeof(label), "%s %.1f %+.0f dBu (%s)", cases[c].name, cases[c].bpm, cases[c].level,
                 bpm_ranges[cases[c].range].name);
        bpm_outcome_t o = run_song(&s, label);
        bool four_floor = cases[c].genre == GENRE_HOUSE || cases[c].genre == GENRE_TECHNO_SPARSE;
        if (four_floor && (o.lock_beats < 0 || o.lock_beats > 8.0)) {
            worst_lock_fail++;
        }
        if (fabs(o.octave_ratio - 1.0) > 0.02) {
            octave_fail++;
        }
        if (o.final_err < 0 || o.final_err > 0.15) {
            err_fail++;
        }
        if (four_floor && (o.phase_ms < 0 || o.phase_ms > 15.0)) {
            phase_fail++;
        }
        printf("%s\n    {\"song\": \"%s\", \"lock_beats\": %.1f, \"mean_err_bpm\": %.3f, \"ratio\": %.3f, "
               "\"beat_clock_err_ms\": %.1f}",
               c ? "," : "", label, o.lock_beats, o.final_err, o.octave_ratio, o.phase_ms);
    }
    printf("\n  ]");
    // CTL-004 is on 4/4 music (four-on-the-floor here); the others are reported
    CHECK(worst_lock_fail == 0, "BPM lock within 8 beats (4/4, 80-180 in its range, 0 to -20 dBu)");
    CHECK(octave_fail == 0, "BPM octave errors");
    CHECK(err_fail == 0, "BPM accuracy 0.15");
    CHECK(phase_fail == 0, "beat clock within 15 ms (4/4)");

    // CTL-005: 5 s of silence (mixer at Dry), then the music again
    song_t gap = {GENRE_HOUSE, 124.0, 0, 0.137, 34.0, 14.0, 19.0, 0, 0, 1};
    bpm_outcome_t og = run_song(&gap, "gap 124");
    CHECK(og.hold_ok == 1, "tempo held through silence");
    CHECK(og.relock_beats >= 0 && og.relock_beats < 10.0, "relock after silence");
    // a new track at a new tempo
    song_t chg = {GENRE_HOUSE, 124.0, 0, 0.137, 40.0, 0, 0, 128.0, 20.0, 1};
    bpm_outcome_t oc = run_song(&chg, "change 124 -> 128");
    CHECK(oc.follow_s >= 0 && oc.follow_s < 8.0, "follows a tempo change");
    item("\"bpm_gap\": {\"hold\": %s, \"relock_beats\": %.1f}", og.hold_ok == 1 ? "true" : "false",
         og.relock_beats);
    item("\"bpm_change\": {\"follow_s\": %.2f}", oc.follow_s);
    if (trace) {
        fclose(trace);
    }
}

// ================================================================ master effects through the DSP brick's engine
#define ARENA_WORDS 90112
static int16_t arena_mem[ARENA_WORDS];
#define BLOCK 32
static uint32_t frame_counter;

static void engine_block(const uint32_t *rx, uint32_t *tx) {
    transport_begin_block(frame_counter);
    bigmem_begin_block();
    fx_engine_process(rx, tx, BLOCK);
    frame_counter += BLOCK;
}

static void silence_block(void) {
    uint32_t rx[BLOCK] = {0}, tx[BLOCK];
    engine_block(rx, tx);
}

static void test_master_fx(void) {
    dsp_tables_init();
    fx_engine_init(arena_mem, ARENA_WORDS);
    fx_engine_set_wait_hook(silence_block);

    transport_t tr = {0};
    double bpm = 125.0;
    tr.period_q8 = (uint32_t)lrint(60.0 / bpm * DSP_FS * 256.0);
    tr.anchor_frame = 1000;
    tr.engaged = 1;
    transport_publish(&tr);

    printf("%s\n  \"master_fx\": [", first_item ? "" : ",");
    first_item = 0;
    int bad = 0;
    for (uint8_t e = 0; e < fx_count; e++) {
        for (uint8_t v = 0; v < fx_table[e]->variants; v++) {
            fx_controls_t c = {{0.9f, 0.5f, 0.7f, 0.6f}, (float)bpm, 9, v};  // division 1-4
            bool ok = fx_engine_load(e, v, &c);
            double peak = 0, energy = 0;
            int nonfinite = 0;
            uint32_t rx[BLOCK], tx[BLOCK];
            for (int b = 0; b < 3 * DSP_FS / BLOCK; b++) {
                for (int k = 0; k < BLOCK; k++) {
                    int16_t l = (int16_t)(6000.0 * nrand());
                    int16_t r = (int16_t)(6000.0 * nrand());
                    rx[k] = ((uint32_t)(uint16_t)l << 16) | (uint16_t)r;
                }
                engine_block(rx, tx);
                for (int k = 0; k < BLOCK; k++) {
                    int16_t l = (int16_t)(tx[k] >> 16);
                    double a = fabs((double)l);
                    if (a != a) {
                        nonfinite++;
                    }
                    if (a > peak) {
                        peak = a;
                    }
                    energy += (double)l * l;
                }
            }
            double rms_db = 20.0 * log10(sqrt(energy / (3.0 * DSP_FS)) / 32768.0 + 1e-12);
            if (!ok || nonfinite || rms_db < -60.0) {
                bad++;
            }
            printf("%s\n    {\"effect\": \"%s\", \"variant\": \"%s\", \"loaded\": %s, \"arena_bytes\": %u, "
                   "\"state_bytes\": %u, \"wet_rms_dbfs\": %.1f, \"peak\": %.0f}",
                   (e || v) ? "," : "", fx_table[e]->name, fx_table[e]->variant_name[v], ok ? "true" : "false",
                   (unsigned)fx_engine_arena_used_bytes(), (unsigned)fx_table[e]->state_bytes, rms_db, peak);
        }
    }
    printf("\n  ]");
    CHECK(bad == 0, "every master effect loads and makes a wet");

    // beat repeat: the loop starts on the grid and repeats the recorded slice exactly
    fx_controls_t c = {{1.0f, 1.0f, 0.0f, 0.5f}, (float)bpm, 6, 0};  // 1/8, no decay, tone open
    fx_engine_load(2, 0, &c);
    tr.engaged = 0;
    transport_publish(&tr);
    for (int b = 0; b < 100; b++) {
        silence_block();
    }
    uint32_t slice = (uint32_t)lrint(60.0 / bpm * 0.5 * DSP_FS);
    tr.engaged = 1;
    transport_publish(&tr);
    static int16_t in_l[4 * DSP_FS], out_l[4 * DSP_FS];
    uint32_t start_frame = frame_counter;
    int total = 2 * DSP_FS / BLOCK * BLOCK;
    for (int i = 0; i < total; i += BLOCK) {
        uint32_t rx[BLOCK], tx[BLOCK];
        for (int k = 0; k < BLOCK; k++) {
            in_l[i + k] = (int16_t)(5000.0 * nrand());
            rx[k] = ((uint32_t)(uint16_t)in_l[i + k] << 16);
        }
        engine_block(rx, tx);
        for (int k = 0; k < BLOCK; k++) {
            out_l[i + k] = (int16_t)(tx[k] >> 16);
        }
    }
    // first grid boundary after engaging
    uint32_t rel = (start_frame - tr.anchor_frame) % slice;
    int rec_start = rel == 0 ? 0 : (int)(slice - rel);
    // the loop plays the slice recorded at rec_start, from rec_start + slice on, again every slice
    double num = 0, den_a = 0, den_b = 0;
    int mid_from = (int)slice / 4, mid_to = 3 * (int)slice / 4;  // away from the edge fades
    for (int rep = 1; rep <= 2; rep++) {
        for (int i = mid_from; i < mid_to; i++) {
            double a = in_l[rec_start + i];
            double b = out_l[rec_start + rep * (int)slice + i];
            num += a * b;
            den_a += a * a;
            den_b += b * b;
        }
    }
    double corr = num / sqrt(den_a * den_b + 1e-9);
    double quiet = 0;
    for (int i = 0; i < rec_start + (int)slice - 64; i++) {
        quiet += fabs((double)out_l[i]);
    }
    CHECK(corr > 0.9, "beat repeat replays the slice on the grid");
    CHECK(quiet == 0.0, "beat repeat silent while recording");
    item("\"repeat\": {\"slice_frames\": %u, \"record_start\": %d, \"loop_correlation\": %.4f, "
         "\"output_while_recording\": %.0f}",
         slice, rec_start, corr, quiet);
}

// ================================================================ beat repeat in the PSRAM (fx/bigmem)
// The host stands in for the 8 MB PSRAM with an array. Core 0's transport is simulated as on the board: every
// block the latest beat and its count give the phrase anchor (transport_phrase_anchor), with +-1 frame of jitter
// as the conversion from microseconds would give. The repeat must start on the bar after engaging, loop the bar it
// recorded, report busy, go silent under a flash hold and take no SRAM.
#define PSRAM_WORDS (8u * 1024u * 1024u / 4u)
static uint32_t psram_mem[PSRAM_WORDS];

typedef struct {
    double bpm;
    uint32_t beat0;  // frame of beat 0
    int jitter;      // +-1 frame on the published anchor
} sim_clock_t;

static void sim_publish(const sim_clock_t *c, uint32_t frame, uint32_t engaged) {
    double period = 60.0 / c->bpm * DSP_FS;
    int64_t k = (int64_t)floor(((double)frame - (double)c->beat0) / period);
    uint32_t beat_frame = c->beat0 + (uint32_t)llround((double)k * period);
    transport_t tr = {0};
    tr.period_q8 = (uint32_t)llround(period * 256.0);
    tr.anchor_frame = transport_phrase_anchor(beat_frame, k, period);
    if (c->jitter) {
        tr.anchor_frame += (uint32_t)((int)(urand() * 3.0) - 1);
    }
    tr.engaged = engaged;
    transport_publish(&tr);
}

static int16_t long_in[24 * DSP_FS], long_out[24 * DSP_FS];

// one engage of the repeat at `division`; returns the loop's correlation with what it recorded (best of +-3
// frames) and the measured and expected record starts
typedef struct {
    double corr;
    int rec_start, expected_start;
    uint32_t slice;
    int busy_while_looping;
    double quiet_before_loop;
} long_result_t;

static long_result_t run_long_repeat(uint8_t division, double bpm, int passes, int jitter) {
    long_result_t res = {0};
    sim_clock_t clk = {bpm, 1000, jitter};
    fx_controls_t c = {{1.0f, 1.0f, 0.0f, 0.5f}, (float)bpm, division, 0};  // no decay, tone open
    fx_engine_load(MASTER_FX_REPEAT, 0, &c);
    uint32_t rx[BLOCK], tx[BLOCK];
    // a while disengaged, to an arbitrary point of the bar
    for (int b = 0; b < 1000; b++) {
        sim_publish(&clk, frame_counter, 0);
        memset(rx, 0, sizeof(rx));
        engine_block(rx, tx);
    }
    double period = 60.0 / bpm * DSP_FS;
    double beats = master_division_beats(division);
    res.slice = (uint32_t)lrint(beats * period);
    // the next grid point (slice, at most a bar) after engaging, from the exact beat times
    double q_beats = beats > MASTER_BAR_BEATS ? MASTER_BAR_BEATS : beats;
    uint32_t start_frame = frame_counter;
    double rel_beats = ((double)start_frame - (double)clk.beat0) / period;
    double m = ceil(rel_beats / q_beats);
    res.expected_start = (int)(clk.beat0 + llround(m * q_beats * period) - (int64_t)start_frame);
    int total = (int)((res.expected_start + (passes + 1) * (int)res.slice) / BLOCK + 2) * BLOCK;
    if (total > (int)(sizeof(long_in) / sizeof(long_in[0]))) {
        total = (int)(sizeof(long_in) / sizeof(long_in[0])) / BLOCK * BLOCK;
    }
    int loop_from = -1;
    for (int i = 0; i < total; i += BLOCK) {
        sim_publish(&clk, frame_counter, 1);
        for (int k = 0; k < BLOCK; k++) {
            long_in[i + k] = (int16_t)(5000.0 * nrand());
            rx[k] = ((uint32_t)(uint16_t)long_in[i + k] << 16) | (uint16_t)long_in[i + k];
        }
        engine_block(rx, tx);
        for (int k = 0; k < BLOCK; k++) {
            long_out[i + k] = (int16_t)(tx[k] >> 16);
            if (loop_from < 0 && long_out[i + k] != 0) {
                loop_from = i + k;
            }
        }
        if (loop_from >= 0 && i > loop_from + BLOCK && bigmem_busy()) {
            res.busy_while_looping = 1;
        }
    }
    // the loop's first sound is one slice after the record start (edge fade: a few frames later)
    res.rec_start = loop_from < 0 ? -1 : loop_from - (int)res.slice;
    double best = -1.0;
    for (int lag = -3; lag <= 3; lag++) {
        int rs = res.expected_start + lag;
        if (rs < 0) {
            continue;
        }
        double num = 0, da = 0, db = 0;
        int from = (int)res.slice / 4, to = 3 * (int)res.slice / 4;
        for (int rep = 1; rep <= passes; rep++) {
            for (int i = from; i < to; i += 3) {
                int o = rs + rep * (int)res.slice + i;
                if (o >= total) {
                    break;
                }
                double a = long_in[rs + i];
                double b = long_out[o];
                num += a * b;
                da += a * a;
                db += b * b;
            }
        }
        double corr = num / sqrt(da * db + 1e-9);
        if (corr > best) {
            best = corr;
        }
    }
    res.corr = best;
    double q = 0;
    for (int i = 0; i < res.expected_start + (int)res.slice - 64 && i < total; i++) {
        q += fabs((double)long_out[i]);
    }
    res.quiet_before_loop = q;
    return res;
}

static void test_repeat_psram(void) {
    // phrase anchor: beat 37 -> 5 beats back to beat 32; beat -3 -> 13 back to beat -16
    uint32_t a1 = transport_phrase_anchor(100000u, 37, 1000.0);
    uint32_t a2 = transport_phrase_anchor(100000u, -3, 1000.0);
    CHECK(a1 == 95000u && a2 == 87000u, "transport phrase anchor");

    // without PSRAM the repeat lives in the arena, bars halved to 0.9 s
    bigmem_attach(0, 0);
    fx_controls_t c = {{1.0f, 1.0f, 0.0f, 0.5f}, 125.0f, (uint8_t)(fx_division_count + 0), 0};
    fx_engine_load(MASTER_FX_REPEAT, 0, &c);
    uint32_t sram_bytes = fx_engine_arena_used_bytes();
    CHECK(sram_bytes > 100000u, "repeat falls back to the SRAM arena without PSRAM");

    bigmem_attach(psram_mem, PSRAM_WORDS);
    CHECK(bigmem_frames(BIGMEM_REPEAT) == PSRAM_WORDS / 2u, "repeat region 4 MB");

    long_result_t half = run_long_repeat(12, 125.0, 3, 1);                        // 1/2: longer than a beat
    long_result_t bar1 = run_long_repeat((uint8_t)fx_division_count, 125.0, 2, 1);        // 1 bar
    long_result_t bar4 = run_long_repeat((uint8_t)(fx_division_count + 2), 124.0, 1, 1);  // 4 bars
    uint32_t psram_arena = fx_engine_arena_used_bytes();

    CHECK(half.corr > 0.9 && abs(half.rec_start - half.expected_start) <= 3, "repeat 1/2 starts on its grid");
    CHECK(bar1.corr > 0.9 && abs(bar1.rec_start - bar1.expected_start) <= 3, "repeat 1 bar starts on the bar");
    CHECK(bar4.corr > 0.9 && abs(bar4.rec_start - bar4.expected_start) <= 3, "repeat 4 bars from PSRAM");
    CHECK(bar1.slice == 92160u, "1 bar at 125 BPM = 92160 frames");
    CHECK(bar1.quiet_before_loop == 0.0, "repeat silent until the loop starts");
    CHECK(bar1.busy_while_looping, "PSRAM busy while the repeat loops");
    CHECK(psram_arena == 0u, "repeat takes no SRAM with PSRAM");

    // flash hold while looping: silence from the next block, then the loop again
    uint32_t rx[BLOCK] = {0}, tx[BLOCK];
    sim_clock_t clk = {125.0, 1000, 0};
    bigmem_hold(true);
    sim_publish(&clk, frame_counter, 1);
    engine_block(rx, tx);
    double held = 0;
    for (int k = 4; k < BLOCK; k++) {
        held = fmax(held, fabs((double)(int16_t)(tx[k] >> 16)));
    }
    bigmem_hold(false);
    double after = 0;
    for (int b = 0; b < 8; b++) {
        sim_publish(&clk, frame_counter, 1);
        engine_block(rx, tx);
        for (int k = 0; k < BLOCK; k++) {
            after = fmax(after, fabs((double)(int16_t)(tx[k] >> 16)));
        }
    }
    CHECK(held < 50.0 && after > 1000.0, "PSRAM hold silences the repeat and releases");

    // disengaged: release fade, then not busy
    for (int b = 0; b < 20; b++) {
        sim_publish(&clk, frame_counter, 0);
        engine_block(rx, tx);
    }
    CHECK(!bigmem_busy(), "PSRAM not busy after the repeat stops");

    item("\"repeat_psram\": {\"sram_fallback_bytes\": %u, \"arena_bytes_with_psram\": %u, "
         "\"half\": {\"slice\": %u, \"start\": %d, \"expected\": %d, \"corr\": %.4f}, "
         "\"bar1\": {\"slice\": %u, \"start\": %d, \"expected\": %d, \"corr\": %.4f}, "
         "\"bar4\": {\"slice\": %u, \"start\": %d, \"expected\": %d, \"corr\": %.4f}, "
         "\"hold_peak\": %.0f, \"after_hold_peak\": %.0f}",
         sram_bytes, psram_arena, half.slice, half.rec_start, half.expected_start, half.corr, bar1.slice,
         bar1.rec_start, bar1.expected_start, bar1.corr, bar4.slice, bar4.rec_start, bar4.expected_start,
         bar4.corr, held, after);
    bigmem_attach(0, 0);
}

// ================================================================ bypass relay K1 (logic/bypass.c, AUD-008)
static void test_bypass(void) {
    bypass_t b;
    bypass_init(&b, false);
    int bad = 0;
    uint32_t first_on = 0;
    // power-up: start-up done at 0.5 s, end cap and 12 V fine from the start
    for (uint32_t t = 0; t <= 6000; t += 10) {
        bool on = bypass_update(&b, t, t >= 500, true, true);
        if (on && !first_on) {
            first_on = t;
        }
    }
    CHECK(first_on == BYPASS_SETTLE_MS, "relay closes 4 s after PWR_OK at power-up");
    // end cap pulled at 7 s: off at once; back at 7.1 s: on 1 s later (the 12 V never left: no 4 s wait)
    bool on_at_7000 = bypass_update(&b, 7000, true, false, true);
    bad += bypass_update(&b, 7100, true, true, true) ? 1 : 0;
    bad += bypass_update(&b, 8050, true, true, true) ? 1 : 0;
    bool on_at_8100 = bypass_update(&b, 8100, true, true, true);
    CHECK(!on_at_7000 && on_at_8100 && b.state == BYPASS_STACK && bad == 0, "no end cap releases, re-arm after 1 s");
    // 12 V low: off at once, state POWER_LOW even with no end cap too
    bool on_low = bypass_update(&b, 10000, true, false, false);
    CHECK(!on_low && b.state == BYPASS_POWER_LOW, "PWR_OK low releases (and wins over no end cap)");
    // 12 V back at 10.2 s without a reset (a sag): VBIAS has moved, so 4 s again, not 1 s
    bad = 0;
    bad += bypass_update(&b, 10200, true, true, true) ? 1 : 0;
    bad += bypass_update(&b, 11200, true, true, true) ? 1 : 0;
    bad += bypass_update(&b, 14190, true, true, true) ? 1 : 0;
    bool on_back = bypass_update(&b, 14200, true, true, true);
    CHECK(on_back && bad == 0, "12 V back after a sag: on 4 s later, not before");
    // a glitch shorter than an update period still restarts the 4 s
    bypass_update(&b, 15000, true, true, false);
    bool glitch = bypass_update(&b, 15010, true, true, true);
    bool glitch_early = bypass_update(&b, 19000, true, true, true);
    bool glitch_on = bypass_update(&b, 19010, true, true, true);
    CHECK(!glitch && !glitch_early && glitch_on, "PWR_OK glitch: stays off until it has held for 4 s");
    // slow 12 V ramp: the MCU runs before PWR_OK goes high at 2 s; the 4 s count from PWR_OK, not from reset
    bypass_t slow;
    bypass_init(&slow, false);
    uint32_t slow_on = 0;
    for (uint32_t t = 0; t <= 8000; t += 10) {
        bool on = bypass_update(&slow, t, t >= 500, true, t >= 2000);
        if (on && !slow_on) {
            slow_on = t;
        }
    }
    CHECK(slow_on == 2000u + BYPASS_SETTLE_MS, "slow 12 V: relay closes 4 s after PWR_OK goes high");
    // before a reset: off for good
    bypass_update(&b, 22000, true, true, true);
    bypass_force_off(&b);
    bool after_force = bypass_update(&b, 30000, true, true, true);
    CHECK(!after_force && b.state == BYPASS_RESET, "forced off before a reset");
    // crash lockout: never on
    bypass_t f;
    bypass_init(&f, true);
    bool any = false;
    for (uint32_t t = 0; t < 10000; t += 10) {
        any |= bypass_update(&f, t, true, true, true);
    }
    CHECK(!any && f.state == BYPASS_FAULT, "crash lockout keeps the relay off");
    item("\"bypass\": {\"first_on_ms\": %u, \"slow_12v_on_ms\": %u, \"switches\": %u}", first_on, slow_on, b.switches);
}

int main(int argc, char **argv) {
    const char *trace_path = argc > 1 ? argv[1] : NULL;
    if (trace_path) {
        snprintf(trace_dir, sizeof(trace_dir), "%s", trace_path);  // dumps go next to the trace: <trace>_acf_*.csv
    }
    printf("{");
    test_ladder();
    test_input();
    test_tap();
    test_pt_servo();
    test_master_fx();
    test_repeat_psram();
    test_bypass();
    test_bpm(trace_path);
    item("\"failures\": %d", failures);
    printf("\n}\n");
    return failures ? 1 : 0;
}
