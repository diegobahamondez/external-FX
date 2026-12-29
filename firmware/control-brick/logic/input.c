// Control brick: encoder, button and knob decoding. See input.h.

#include "input.h"

// transition table, index prev << 2 | now: +1 along 00 -> 10 -> 11 -> 01 -> 00 (A leads), -1 backwards,
// 0 for no change or an impossible double step (bounce on both contacts)
static const int8_t quad_table[16] = {
    0,  -1, +1, 0,   // from 00: to 00, 01, 10, 11
    +1, 0,  0,  -1,  // from 01
    -1, 0,  0,  +1,  // from 10
    0,  +1, -1, 0,   // from 11
};

void enc_decoder_init(enc_decoder_t *e, bool a, bool b) {
    e->prev = (uint8_t)((a ? 2u : 0u) | (b ? 1u : 0u));
    e->acc = 0;
}

int enc_decoder_feed(enc_decoder_t *e, bool a, bool b) {
    uint8_t now = (uint8_t)((a ? 2u : 0u) | (b ? 1u : 0u));
    if (now == e->prev) {
        return 0;
    }
    e->acc = (int8_t)(e->acc + quad_table[(e->prev << 2) | now]);
    e->prev = now;
    if (now == 0u || now == 3u) {  // a detent position
        int out = 0;
        if (e->acc >= 2) {
            out = 1;
        } else if (e->acc <= -2) {
            out = -1;
        }
        e->acc = 0;
        return out;
    }
    return 0;
}

void debounce_init(debounce_t *d, uint8_t limit) {
    d->count = 0;
    d->limit = limit;
    d->pressed = false;
}

bool debounce_feed(debounce_t *d, bool raw_pressed) {
    if (raw_pressed == d->pressed) {
        d->count = 0;
        return false;
    }
    if (++d->count < d->limit) {
        return false;
    }
    d->count = 0;
    d->pressed = raw_pressed;
    return true;
}

void push_gesture_init(push_gesture_t *g, uint32_t long_ms) {
    g->down = false;
    g->turned = false;
    g->long_sent = false;
    g->down_ms = 0;
    g->long_ms = long_ms;
}

push_event_t push_gesture_edge(push_gesture_t *g, bool pressed, uint32_t now_ms) {
    if (pressed) {
        g->down = true;
        g->turned = false;
        g->long_sent = false;
        g->down_ms = now_ms;
        return PUSH_EV_NONE;
    }
    if (!g->down) {
        return PUSH_EV_NONE;
    }
    g->down = false;
    if (g->turned || g->long_sent) {
        return PUSH_EV_NONE;
    }
    return PUSH_EV_CLICK;
}

push_event_t push_gesture_poll(push_gesture_t *g, uint32_t now_ms) {
    if (g->down && !g->turned && !g->long_sent && now_ms - g->down_ms >= g->long_ms) {
        g->long_sent = true;
        return PUSH_EV_LONG;
    }
    return PUSH_EV_NONE;
}

bool push_gesture_turn(push_gesture_t *g) {
    if (!g->down || g->long_sent) {
        return false;
    }
    g->turned = true;
    return true;
}

#define KNOB_ADC_LO 40.0f    // about 1 % of the track at each end reads as the end value
#define KNOB_ADC_HI 4055.0f
#define KNOB_ALPHA 0.35f     // at about 40 averages per second: time constant about 0.07 s
#define KNOB_HYST 0.75f      // percent

void knob_filter_init(knob_filter_t *k) {
    k->y = 0.0f;
    k->out = 0;
    k->started = false;
}

bool knob_filter_feed(knob_filter_t *k, uint16_t adc12) {
    float x = (float)adc12;
    if (!k->started) {
        k->y = x;
    } else {
        k->y += KNOB_ALPHA * (x - k->y);
    }
    float pct = (k->y - KNOB_ADC_LO) * 100.0f / (KNOB_ADC_HI - KNOB_ADC_LO);
    if (pct < 0.0f) {
        pct = 0.0f;
    }
    if (pct > 100.0f) {
        pct = 100.0f;
    }
    int rounded = (int)(pct + 0.5f);
    if (!k->started) {
        k->started = true;
        k->out = (uint8_t)rounded;
        return true;
    }
    float d = pct - (float)k->out;
    if ((d >= KNOB_HYST || d <= -KNOB_HYST) && rounded != k->out) {
        k->out = (uint8_t)rounded;
        return true;
    }
    return false;
}
