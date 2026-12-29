// Control brick: the 2 kHz sampler. See sampler.h.

#include "sampler.h"

#include "board.h"
#include "hardware/adc.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"
#include "input.h"
#include "pico/time.h"

#define PERIOD_US 500
#define DEBOUNCE_SAMPLES 10  // 5 ms
#define BPM_RING 1024        // 0.5 s
#define LADDER_RING 128
#define EVENT_RING 64
#define KNOB_AVERAGE 16

static repeating_timer_t timer;

static uint16_t bpm_ring[BPM_RING];
static volatile uint32_t bpm_head;  // written by the interrupt
static uint32_t bpm_tail;
static volatile uint32_t bpm_lost;
static volatile int64_t bpm_last_us;

static uint32_t ladder_ring[LADDER_RING];  // ladder << 16 | btn
static volatile uint32_t ladder_head;
static uint32_t ladder_tail;
static uint16_t ladder_pending;  // LADDER read on the previous tick, waiting for its BTN
static bool odd_tick;

static uint32_t knob_sum[PANEL_KNOBS];
static uint8_t knob_n;     // samples in knob_sum of the last knob (all three advance together)
static uint8_t knob_next;  // knob read on this tick
static volatile uint16_t knob_avg[PANEL_KNOBS];
static volatile uint32_t knob_seq;
static uint32_t knob_seen;

static input_event_t events[EVENT_RING];
static volatile uint32_t ev_head;
static uint32_t ev_tail;

static enc_decoder_t enc;
static debounce_t keys[KEY_COUNT];
static int64_t key_edge_us[KEY_COUNT];
static bool key_raw_last[KEY_COUNT];
static const uint8_t key_pin[KEY_COUNT] = {PIN_TAP, PIN_BTN_SYNC, PIN_BTN_AUTO, PIN_ENC_SW, PIN_BTN_FX};

static void push_event(uint8_t kind, uint8_t key, int8_t delta, int64_t t_us) {
    uint32_t h = ev_head;
    if (h - ev_tail >= EVENT_RING) {
        return;  // full: the main loop is far behind; drop
    }
    input_event_t *e = &events[h % EVENT_RING];
    e->kind = kind;
    e->key = key;
    e->delta = delta;
    e->t_us = t_us;
    __asm volatile("dmb" ::: "memory");
    ev_head = h + 1;
}

static uint16_t read_adc(uint input) {
    adc_select_input(input);
    return adc_read();
}

static bool tick(repeating_timer_t *rt) {
    (void)rt;
    int64_t now = (int64_t)time_us_64();

    // BPM_ENV every tick
    uint16_t v = read_adc(ADC_IN_BPM);
    uint32_t h = bpm_head;
    if (h - bpm_tail >= BPM_RING) {
        bpm_lost++;
    } else {
        bpm_ring[h % BPM_RING] = v;
        __asm volatile("dmb" ::: "memory");
        bpm_head = h + 1;
    }
    bpm_last_us = now;

    // LADDER and BTN on alternate ticks
    if (!odd_tick) {
        ladder_pending = read_adc(ADC_IN_LADDER);
    } else {
        uint16_t btn = read_adc(ADC_IN_BTN);
        uint32_t lh = ladder_head;
        if (lh - ladder_tail < LADDER_RING) {
            ladder_ring[lh % LADDER_RING] = ((uint32_t)ladder_pending << 16) | btn;
            __asm volatile("dmb" ::: "memory");
            ladder_head = lh + 1;
        }
    }
    odd_tick = !odd_tick;

    // one knob per tick; a set of averages after KNOB_AVERAGE rounds
    knob_sum[knob_next] += read_adc(ADC_IN_KNOB0 + knob_next);
    if (++knob_next == PANEL_KNOBS) {
        knob_next = 0;
        if (++knob_n == KNOB_AVERAGE) {
            for (int i = 0; i < PANEL_KNOBS; i++) {
                knob_avg[i] = (uint16_t)(knob_sum[i] / KNOB_AVERAGE);
                knob_sum[i] = 0;
            }
            knob_n = 0;
            knob_seq++;
        }
    }

    // encoder
    uint64_t all = gpio_get_all64();
    bool a = (all >> PIN_ENC_A) & 1u;
    bool b = (all >> PIN_ENC_B) & 1u;
    int step = enc_decoder_feed(&enc, a, b);
    if (step) {
        push_event(IN_ENC_STEP, KEY_ENC, (int8_t)(ENC_REVERSE ? -step : step), now);
    }

    // buttons: active low. The edge time is the first sample at the new level, so TAP timing does not carry
    // the 5 ms debounce delay.
    for (int k = 0; k < KEY_COUNT; k++) {
        bool raw = ((all >> key_pin[k]) & 1u) == 0;
        if (raw != key_raw_last[k]) {
            key_raw_last[k] = raw;
            if (raw != keys[k].pressed) {
                key_edge_us[k] = now;
            }
        }
        if (debounce_feed(&keys[k], raw)) {
            push_event(keys[k].pressed ? IN_KEY_DOWN : IN_KEY_UP, (uint8_t)k, 0, key_edge_us[k]);
        }
    }
    return true;
}

void sampler_start(void) {
    adc_init();
    adc_gpio_init(PIN_LADDER);
    adc_gpio_init(PIN_BTN);
    adc_gpio_init(PIN_BPM_ENV);
    adc_gpio_init(PIN_KNOB_LEVEL);
    adc_gpio_init(PIN_KNOB_FEEDBACK);
    adc_gpio_init(PIN_KNOB_TONE);

    // TAP and the encoder have external pull-ups; SYNC, AUTO and FX ON use the internal ones
    const uint8_t ext_pullup[] = {PIN_TAP, PIN_ENC_A, PIN_ENC_B, PIN_ENC_SW};
    for (unsigned i = 0; i < sizeof(ext_pullup); i++) {
        gpio_init(ext_pullup[i]);
        gpio_set_dir(ext_pullup[i], GPIO_IN);
        gpio_disable_pulls(ext_pullup[i]);
    }
    gpio_init(PIN_BTN_SYNC);
    gpio_set_dir(PIN_BTN_SYNC, GPIO_IN);
    gpio_pull_up(PIN_BTN_SYNC);
    gpio_init(PIN_BTN_AUTO);
    gpio_set_dir(PIN_BTN_AUTO, GPIO_IN);
    gpio_pull_up(PIN_BTN_AUTO);
    gpio_init(PIN_BTN_FX);
    gpio_set_dir(PIN_BTN_FX, GPIO_IN);
    gpio_pull_up(PIN_BTN_FX);

    enc_decoder_init(&enc, gpio_get(PIN_ENC_A), gpio_get(PIN_ENC_B));
    for (int k = 0; k < KEY_COUNT; k++) {
        debounce_init(&keys[k], DEBOUNCE_SAMPLES);
        key_raw_last[k] = false;
    }
    // negative period: every 500 us from the previous target, not from the end of the callback
    add_repeating_timer_us(-PERIOD_US, tick, NULL, &timer);
}

bool sampler_next_event(input_event_t *e) {
    if (ev_tail == ev_head) {
        return false;
    }
    __asm volatile("dmb" ::: "memory");
    *e = events[ev_tail % EVENT_RING];
    ev_tail++;
    return true;
}

bool sampler_next_bpm(uint16_t *adc) {
    if (bpm_tail == bpm_head) {
        return false;
    }
    __asm volatile("dmb" ::: "memory");
    *adc = bpm_ring[bpm_tail % BPM_RING];
    bpm_tail++;
    return true;
}

uint32_t sampler_bpm_lost(void) {
    return bpm_lost;
}

void sampler_bpm_clock(uint32_t *index, int64_t *t_us) {
    uint32_t irq = save_and_disable_interrupts();
    *index = bpm_head;  // samples written so far: the most recent has index head - 1
    *t_us = bpm_last_us;
    restore_interrupts(irq);
}

bool sampler_next_ladder(uint16_t *ladder, uint16_t *btn) {
    if (ladder_tail == ladder_head) {
        return false;
    }
    __asm volatile("dmb" ::: "memory");
    uint32_t v = ladder_ring[ladder_tail % LADDER_RING];
    ladder_tail++;
    *ladder = (uint16_t)(v >> 16);
    *btn = (uint16_t)(v & 0xFFFFu);
    return true;
}

bool sampler_knobs(uint16_t adc[3]) {
    uint32_t irq = save_and_disable_interrupts();
    uint32_t seq = knob_seq;
    for (int i = 0; i < PANEL_KNOBS; i++) {
        adc[i] = knob_avg[i];
    }
    restore_interrupts(irq);
    if (seq == knob_seen) {
        return false;
    }
    knob_seen = seq;
    return true;
}

bool sampler_key_down(key_id_t k) {
    return !gpio_get(key_pin[k]);
}
