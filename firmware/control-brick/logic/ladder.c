// Control brick: LADDER / BTN decoding. See ladder.h.

#include "ladder.h"

#include <math.h>

#define ADC_SCALE 4096.0f
#define NO_END_CAP_COUNT 3700  // above every ladder with 1-10 bricks (10 bricks: about 3330)
#define WINDOW_FRACTION 0.4f   // accept a reading within 40 % of the gap to the neighbouring level
#define BTN_IDLE_FRACTION 0.5f // BTN below half the lowest button level = idle

const ladder_params_t ladder_default_params = {
    .r_sense = 4700.0f,
    .r_brick_half = 1000.0f,
    .r_btn_load = 1.0e6f,
};

static float clamp_count(float c) {
    if (c < 0.0f) {
        return 0.0f;
    }
    if (c > (float)LADDER_ADC_FULL) {
        return (float)LADDER_ADC_FULL;
    }
    return c;
}

float ladder_expected_count(const ladder_params_t *p, int n_bricks) {
    float r_low = 2.0f * p->r_brick_half * (float)n_bricks;
    return clamp_count(ADC_SCALE * r_low / (p->r_sense + r_low));
}

// node j counted from the end cap: j half-resistors below it (1 .. 2n)
static float node_count_loaded(const ladder_params_t *p, int n_bricks, int j) {
    float r_below = p->r_brick_half * (float)j;
    float r_above = p->r_sense + p->r_brick_half * (float)(2 * n_bricks - j);
    float r_eff = r_below * p->r_btn_load / (r_below + p->r_btn_load);
    return clamp_count(ADC_SCALE * r_eff / (r_above + r_eff));
}

// DIV- of brick p sits at the brick's left end: 2 (n - p + 1) halves above the end cap; DIV+ one half lower
static int button_node(int n_bricks, int position, bool plus) {
    int j = 2 * (n_bricks - position + 1);
    return plus ? j - 1 : j;
}

float ladder_expected_button(const ladder_params_t *p, int n_bricks, int position, bool plus) {
    return node_count_loaded(p, n_bricks, button_node(n_bricks, position, plus));
}

int ladder_decode_count(const ladder_params_t *p, uint16_t adc) {
    if (adc >= NO_END_CAP_COUNT) {
        return LADDER_NO_END_CAP;
    }
    float x = (float)adc;
    float e5 = ladder_expected_count(p, LADDER_MAX_BRICKS);
    float e6 = ladder_expected_count(p, LADDER_MAX_BRICKS + 1);
    if (x > e5 + WINDOW_FRACTION * (e6 - e5)) {
        return x >= e6 - WINDOW_FRACTION * (e6 - e5) ? LADDER_TOO_MANY : LADDER_BETWEEN;
    }
    for (int n = 0; n <= LADDER_MAX_BRICKS; n++) {
        float e = ladder_expected_count(p, n);
        float below = n > 0 ? e - ladder_expected_count(p, n - 1) : e;  // 0 bricks: window down to 0
        float above = ladder_expected_count(p, n + 1) - e;
        float lo = n > 0 ? e - WINDOW_FRACTION * below : -1.0f;
        float hi = e + WINDOW_FRACTION * above;
        if (x >= lo && x <= hi) {
            return n;
        }
    }
    return LADDER_BETWEEN;
}

bool ladder_decode_button(const ladder_params_t *p, int n_bricks, uint16_t adc, int *position, bool *plus) {
    if (n_bricks <= 0 || n_bricks > LADDER_MAX_BRICKS) {
        return false;
    }
    float x = (float)adc;
    int nodes = 2 * n_bricks;
    if (x < BTN_IDLE_FRACTION * node_count_loaded(p, n_bricks, 1)) {
        return false;
    }
    for (int j = 1; j <= nodes; j++) {
        float e = node_count_loaded(p, n_bricks, j);
        float lo_gap = j > 1 ? e - node_count_loaded(p, n_bricks, j - 1) : e;
        float hi_gap = j < nodes ? node_count_loaded(p, n_bricks, j + 1) - e : lo_gap;
        if (x >= e - WINDOW_FRACTION * lo_gap && x <= e + WINDOW_FRACTION * hi_gap) {
            // j = 2 (n - p + 1) for DIV-, one less for DIV+
            bool is_plus = (j & 1) != 0;
            int jm = is_plus ? j + 1 : j;
            *position = n_bricks + 1 - jm / 2;
            *plus = is_plus;
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------- debounced readers

void ladder_count_filter_init(ladder_count_filter_t *f, uint16_t settle_ms) {
    f->candidate = LADDER_BETWEEN;
    f->stable = LADDER_BETWEEN;
    f->same_ms = 0;
    f->settle_ms = settle_ms;
}

bool ladder_count_filter_feed(ladder_count_filter_t *f, const ladder_params_t *p, uint16_t adc) {
    int n = ladder_decode_count(p, adc);
    if (n == LADDER_BETWEEN) {
        f->same_ms = 0;
        return false;
    }
    if (n != f->candidate) {
        f->candidate = n;
        f->same_ms = 0;
        return false;
    }
    if (f->same_ms < f->settle_ms) {
        f->same_ms++;
        return false;
    }
    if (f->stable != n) {
        f->stable = n;
        return true;
    }
    return false;
}

void ladder_button_filter_init(ladder_button_filter_t *f, uint16_t settle_ms, uint16_t release_ms) {
    f->settle_ms = settle_ms;
    f->release_ms = release_ms;
    f->cand_pos = 0;
    f->cand_plus = false;
    f->cand_ms = 0;
    f->idle_ms = 0;
    f->armed = false;
}

bool ladder_button_filter_feed(ladder_button_filter_t *f, const ladder_params_t *p, int n_bricks, uint16_t adc,
                               int *position, bool *plus) {
    int pos = 0;
    bool pl = false;
    bool pressed = ladder_decode_button(p, n_bricks, adc, &pos, &pl);
    bool idle = !pressed && (n_bricks <= 0 || (float)adc < BTN_IDLE_FRACTION * node_count_loaded(p, n_bricks, 1));

    if (idle) {
        f->cand_pos = 0;
        f->cand_ms = 0;
        if (f->idle_ms < f->release_ms) {
            f->idle_ms++;
        } else {
            f->armed = true;
        }
        return false;
    }
    f->idle_ms = 0;
    if (!pressed) {
        f->cand_pos = 0;  // between windows: moving
        f->cand_ms = 0;
        return false;
    }
    if (pos != f->cand_pos || pl != f->cand_plus) {
        f->cand_pos = pos;
        f->cand_plus = pl;
        f->cand_ms = 0;
        return false;
    }
    if (f->cand_ms < f->settle_ms) {
        f->cand_ms++;
        return false;
    }
    if (!f->armed) {
        return false;  // still the same press, or not idle long enough since the last one
    }
    f->armed = false;
    *position = pos;
    *plus = pl;
    return true;
}
