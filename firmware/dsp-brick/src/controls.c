// DSP brick: pots on ADC0-ADC3 (CTR 50k B, CCW end = GND, 100 nF at each input) and the DIV buttons
// (SW1 / SW2 to GND, internal pull-ups). Gestures per docs/stack-interface.md 6a: DIV- / DIV+ alone, a short
// press of both, both held 2 s.

#include "controls.h"

#include "board.h"
#include "hardware/adc.h"
#include "hardware/gpio.h"
#include "pico/time.h"

#define KNOBS 4
#define ADC_OVERSAMPLE 8
#define SMOOTH_SHIFT 3        // IIR on the oversampled reading: 1/8 per pass (each knob read every 4 ms)
#define HYSTERESIS 6          // in 12-bit counts: knobs report a change only beyond this
#define END_DEADBAND 24       // counts at each end that read as exactly 0 / 1
#define DEBOUNCE_MS 20
#define LONG_PRESS_MS 2000
#define EVENT_QUEUE 8

static int32_t knob_filtered[KNOBS];  // 12-bit counts << 8
static int32_t knob_reported[KNOBS];  // 12-bit counts
static volatile bool knobs_changed;
static int next_knob;

typedef struct {
    uint pin;
    bool stable_down;
    bool raw_last;
    uint32_t changed_ms;
} button_t;

static button_t buttons[2];
static bool episode_active;
static bool episode_combo;  // both were down together at some point
static bool episode_long_sent;
static uint32_t combo_start_ms;
static uint8_t first_button;

static button_event_t queue[EVENT_QUEUE];
static uint8_t q_head, q_tail;

static void push_event(button_event_t e) {
    uint8_t next = (uint8_t)((q_head + 1) % EVENT_QUEUE);
    if (next != q_tail) {
        queue[q_head] = e;
        q_head = next;
    }
}

button_event_t controls_next_event(void) {
    if (q_tail == q_head) {
        return BTN_EV_NONE;
    }
    button_event_t e = queue[q_tail];
    q_tail = (uint8_t)((q_tail + 1) % EVENT_QUEUE);
    return e;
}

static uint32_t read_adc(int knob) {
    adc_select_input((uint)(POT_ADC_FIRST + knob));
    uint32_t sum = 0;
    for (int i = 0; i < ADC_OVERSAMPLE; i++) {
        sum += adc_read();
    }
    return sum / ADC_OVERSAMPLE;
}

void controls_init(void) {
    adc_init();
    const uint pots[KNOBS] = {PIN_POT_LEVEL, PIN_POT_TONE, PIN_POT_DECAY, PIN_POT_4};
    for (int i = 0; i < KNOBS; i++) {
        adc_gpio_init(pots[i]);
    }
    for (int i = 0; i < KNOBS; i++) {
        uint32_t v = read_adc(i);
        knob_filtered[i] = (int32_t)v << 8;
        knob_reported[i] = (int32_t)v;
    }
    knobs_changed = true;

    const uint pins[2] = {PIN_DIV_MINUS, PIN_DIV_PLUS};
    for (int i = 0; i < 2; i++) {
        gpio_init(pins[i]);
        gpio_set_dir(pins[i], GPIO_IN);
        gpio_pull_up(pins[i]);
        buttons[i].pin = pins[i];
        buttons[i].stable_down = false;
        buttons[i].raw_last = false;
        buttons[i].changed_ms = 0;
    }
}

static void poll_knob(void) {
    int k = next_knob;
    next_knob = (next_knob + 1) % KNOBS;
    int32_t v = (int32_t)read_adc(k) << 8;
    knob_filtered[k] += (v - knob_filtered[k]) >> SMOOTH_SHIFT;
    int32_t counts = knob_filtered[k] >> 8;
    int32_t diff = counts - knob_reported[k];
    if (diff > HYSTERESIS || diff < -HYSTERESIS || (counts <= END_DEADBAND && knob_reported[k] > END_DEADBAND)
        || (counts >= 4095 - END_DEADBAND && knob_reported[k] < 4095 - END_DEADBAND)) {
        knob_reported[k] = counts;
        knobs_changed = true;
    }
}

static void poll_buttons(uint32_t now) {
    for (int i = 0; i < 2; i++) {
        button_t *b = &buttons[i];
        bool raw = !gpio_get(b->pin);  // pressed = low
        if (raw != b->raw_last) {
            b->raw_last = raw;
            b->changed_ms = now;
        } else if (raw != b->stable_down && now - b->changed_ms >= DEBOUNCE_MS) {
            b->stable_down = raw;
        }
    }

    bool minus = buttons[0].stable_down;
    bool plus = buttons[1].stable_down;
    if (!episode_active && (minus || plus)) {
        episode_active = true;
        episode_combo = false;
        episode_long_sent = false;
        first_button = minus ? 0 : 1;
    }
    if (!episode_active) {
        return;
    }
    if (minus && plus) {
        if (!episode_combo) {
            episode_combo = true;
            combo_start_ms = now;
        } else if (!episode_long_sent && now - combo_start_ms >= LONG_PRESS_MS) {
            episode_long_sent = true;
            push_event(BTN_EV_BOTH_LONG);
        }
    }
    if (!minus && !plus) {
        episode_active = false;
        if (episode_combo) {
            if (!episode_long_sent) {
                push_event(BTN_EV_BOTH_SHORT);
            }
        } else {
            push_event(first_button == 0 ? BTN_EV_MINUS : BTN_EV_PLUS);
        }
    }
}

void controls_poll_1ms(void) {
    poll_knob();
    poll_buttons(to_ms_since_boot(get_absolute_time()));
}

float controls_knob(int index) {
    int32_t c = knob_reported[index];
    if (c <= END_DEADBAND) {
        return 0.0f;
    }
    if (c >= 4095 - END_DEADBAND) {
        return 1.0f;
    }
    return (float)(c - END_DEADBAND) / (float)(4095 - 2 * END_DEADBAND);
}

bool controls_knobs_changed(void) {
    bool c = knobs_changed;
    knobs_changed = false;
    return c;
}
