// DSP brick: panel LED patterns, run from the 1 ms control loop on core 0.

#include "led.h"

#include "board.h"
#include "hardware/gpio.h"

#define CODE_ON_MS 180
#define CODE_OFF_MS 220
#define CODE_PAUSE_MS 900
#define ACK_MS 60
#define TEMPO_GAP_MS 40
#define FAULT_HALF_MS 100

static led_normal_t normal_mode;
static uint32_t tempo_period_ms;
static uint32_t tick;

static int code_n;           // 0 = no code running
static bool code_repeat;
static uint32_t code_t;      // ms into the current code sequence
static uint32_t ack_left;

void led_init(void) {
    gpio_init(PIN_LED);
    gpio_set_dir(PIN_LED, GPIO_OUT);
    gpio_put(PIN_LED, 1);
}

void led_set_normal(led_normal_t mode, float bpm) {
    normal_mode = mode;
    tempo_period_ms = bpm >= 20.0f ? (uint32_t)(60000.0f / bpm) : 0;
}

void led_blink_code(int n) {
    code_n = n;
    code_repeat = false;
    code_t = 0;
}

void led_blink_code_repeat(int n) {
    code_n = n;
    code_repeat = true;
    code_t = 0;
}

void led_stop_code(void) {
    code_n = 0;
}

void led_ack(void) {
    ack_left = ACK_MS;
}

static bool code_level(void) {
    // dark lead-in, then n x (on, off), then a pause
    uint32_t t = code_t;
    if (t < CODE_PAUSE_MS / 2) {
        return false;
    }
    t -= CODE_PAUSE_MS / 2;
    uint32_t cycle = CODE_ON_MS + CODE_OFF_MS;
    uint32_t blinks_ms = cycle * (uint32_t)code_n;
    if (t < blinks_ms) {
        return (t % cycle) < CODE_ON_MS;
    }
    if (t < blinks_ms + CODE_PAUSE_MS) {
        return false;
    }
    // sequence finished
    if (code_repeat) {
        code_t = 0;
    } else {
        code_n = 0;
    }
    return false;
}

static bool normal_level(void) {
    switch (normal_mode) {
        case LED_FAULT:
            return (tick / FAULT_HALF_MS) & 1u;
        case LED_NORMAL_TEMPO:
            if (tempo_period_ms) {
                return (tick % tempo_period_ms) >= TEMPO_GAP_MS;
            }
            return true;
        case LED_NORMAL_ON:
        default:
            return true;
    }
}

void led_poll_1ms(void) {
    tick++;
    bool on;
    if (code_n > 0) {
        on = code_level();
        code_t++;
    } else if (ack_left > 0) {
        ack_left--;
        on = false;
    } else {
        on = normal_level();
    }
    gpio_put(PIN_LED, on);
}
