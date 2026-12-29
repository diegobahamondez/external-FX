// Control brick: master of the brick bus. See bus.h.

#include "bus.h"

#include <stdio.h>
#include <string.h>

#include "board.h"
#include "fx.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/pwm.h"
#include "pico/time.h"
#include "power.h"
#include "sampler.h"

// ---- ICD-3 registers used here
enum {
    REG_ID = 0x00,
    REG_FW_MAJOR = 0x01,
    REG_STATUS = 0x03,
    REG_EVENT_COUNT = 0x04,
    REG_EFFECT = 0x06,
    REG_DISPLAY = 0x10,
    REG_EFFECT_NAME = 0x14,
    REG_BPM_X10 = 0x20,
    REG_SYNC = 0x22,
    REG_ADDRESS = 0x2F,
};
#define DSP_ID 0xD5
#define DSP_DEFAULT_ADDR 0x30
#define DAC_ECHO 0x62
#define DAC_DELAY 0x63

#define I2C_TIMEOUT_US 120000  // ICD-3: a brick saving its settings stretches the clock for about 50 ms
#define SEL_SETTLE_MS 5
#define ASSIGN_RETRY_MS 1000   // ICD-3: a DSP brick needs about 100 ms after power-up
#define DSP_POLL_SLOT_MS 10    // one DSP brick per slot: 20 Hz each with 5
#define DSP_REFRESH_MS 2000
#define TEMPO_REFRESH_MS 5000
#define PT_GATE_US 20000
#define PT_ISOLATE_US 2000
#define PT_RECHECK_MS 1000
#define PT_PRESENT_EDGES 20    // in 10 ms: 2 kHz, far below any PT2399 clock / 16

static stack_info_t stack;
static uint pwm_slice;
static bool sync_on;
static float tempo_bpm;
static uint8_t pt_division[2] = {9, 6};

static ladder_count_filter_t count_filter;
static ladder_button_filter_t button_filter;

#define EVENT_RING 16
static bus_event_t events[EVENT_RING];
static uint32_t ev_head, ev_tail;

// per DSP brick: pending writes
static uint8_t tempo_dirty;  // bit p: tempo and sync to send to position p
static uint32_t last_tempo_refresh_ms;
static uint32_t last_slot_ms;
static int poll_pos;
static uint32_t last_refresh_ms[BUS_POSITIONS + 1];

// PT measurement state machine
typedef enum { PT_IDLE, PT_SETTLE, PT_COUNT } pt_phase_t;
static pt_phase_t pt_phase;
static int pt_pos;
static uint64_t pt_t0;

// ---------------------------------------------------------------- lines
static void sel_low(int p) {
    gpio_set_dir(PIN_SEL1 + p - 1, GPIO_OUT);  // output value is 0: pulls the line low
}

static void sel_release(int p) {
    gpio_set_dir(PIN_SEL1 + p - 1, GPIO_IN);  // 4.7 k to +5V takes it high
}

static void sel_all_low(void) {
    for (int p = 1; p <= BUS_SEL_COUNT; p++) {
        sel_low(p);
    }
}

// only position p low: every other PT2399 brick's divider is held in reset and lets go of CLK_COUNT
static void sel_isolate(int p) {
    for (int q = 1; q <= BUS_SEL_COUNT; q++) {
        if (q == p) {
            sel_low(q);
        } else {
            sel_release(q);
        }
    }
}

static void sync_line(bool on) {
    gpio_set_dir(PIN_SYNC_OFF, on ? GPIO_OUT : GPIO_IN);  // low = the control brick sets the tempo
}

static void open_drain_init(uint pin) {
    gpio_init(pin);
    gpio_disable_pulls(pin);
    gpio_put(pin, 0);
    gpio_set_dir(pin, GPIO_IN);
}

// ---------------------------------------------------------------- I2C
static bool i2c_wr(uint8_t addr, const uint8_t *buf, size_t n) {
    int r = i2c_write_timeout_us(BUS_I2C, addr, buf, n, false, I2C_TIMEOUT_US);
    if (r != (int)n) {
        stack.i2c_errors++;
        return false;
    }
    return true;
}

static bool reg_read(uint8_t addr, uint8_t reg, uint8_t *buf, size_t n) {
    if (i2c_write_timeout_us(BUS_I2C, addr, &reg, 1, true, I2C_TIMEOUT_US) != 1) {
        return false;  // no ACK: not counted as an error (probing)
    }
    if (i2c_read_timeout_us(BUS_I2C, addr, buf, n, false, I2C_TIMEOUT_US) != (int)n) {
        stack.i2c_errors++;
        return false;
    }
    return true;
}

static bool probe_dsp(uint8_t addr) {
    uint8_t id = 0;
    return reg_read(addr, REG_ID, &id, 1) && id == DSP_ID;
}

static bool probe_dac(uint8_t addr) {
    uint8_t b[3];
    return i2c_read_timeout_us(BUS_I2C, addr, b, 3, false, I2C_TIMEOUT_US) == 3;
}

// MCP4725 fast write, normal power mode; never the EEPROM (no wear, no 50 ms write)
static bool dac_write(uint8_t addr, uint16_t code) {
    uint8_t b[2] = {(uint8_t)((code >> 8) & 0x0F), (uint8_t)(code & 0xFF)};
    return i2c_wr(addr, b, 2);
}

static uint8_t dac_addr_of(brick_kind_t k) {
    return k == BRICK_ECHO ? DAC_ECHO : DAC_DELAY;
}

// ---------------------------------------------------------------- CLK_COUNT
static uint32_t count_edges_blocking(int position, uint32_t gate_us) {
    power_watchdog_kick();  // the scan blocks the main loop for 1-1.5 s
    sel_isolate(position);
    sleep_us(PT_ISOLATE_US);
    pwm_set_counter(pwm_slice, 0);
    uint64_t t0 = time_us_64();
    sleep_us(gate_us);
    uint32_t n = pwm_get_counter(pwm_slice);
    uint32_t dt = (uint32_t)(time_us_64() - t0);
    sel_all_low();
    return dt ? (uint32_t)((uint64_t)n * gate_us / dt) : n;
}

// ---------------------------------------------------------------- events
static void push_event(const bus_event_t *e) {
    if (ev_head - ev_tail < EVENT_RING) {
        events[ev_head % EVENT_RING] = *e;
        ev_head++;
    }
}

bool bus_next_event(bus_event_t *e) {
    if (ev_tail == ev_head) {
        return false;
    }
    *e = events[ev_tail % EVENT_RING];
    ev_tail++;
    return true;
}

const stack_info_t *bus_stack(void) {
    return &stack;
}

// ---------------------------------------------------------------- init
void bus_init(bool sync) {
    memset(&stack, 0, sizeof(stack));
    stack.ladder = LADDER_BETWEEN;
    sync_on = sync;

    i2c_init(BUS_I2C, BUS_I2C_HZ);
    gpio_set_function(PIN_BUS_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_BUS_SCL, GPIO_FUNC_I2C);
    gpio_disable_pulls(PIN_BUS_SDA);  // 4.7 k to +5V on the board; no pull to +3V3 on a 5 V line
    gpio_disable_pulls(PIN_BUS_SCL);

    for (int p = 1; p <= BUS_SEL_COUNT; p++) {
        open_drain_init(PIN_SEL1 + p - 1);
    }
    sel_all_low();  // normal state (ICD-1 6): every SEL low, a PT2399 brick's divider runs
    open_drain_init(PIN_SYNC_OFF);
    sync_line(sync_on);

    gpio_set_function(PIN_CLK_COUNT, GPIO_FUNC_PWM);
    gpio_disable_pulls(PIN_CLK_COUNT);
    pwm_slice = pwm_gpio_to_slice_num(PIN_CLK_COUNT);
    pwm_config cfg = pwm_get_default_config();
    pwm_config_set_clkdiv_mode(&cfg, PWM_DIV_B_RISING);
    pwm_config_set_clkdiv(&cfg, 1.0f);
    pwm_init(pwm_slice, &cfg, true);

    ladder_count_filter_init(&count_filter, 50);
    ladder_button_filter_init(&button_filter, 15, 30);
}

// ---------------------------------------------------------------- ladder (1 kHz)
void bus_ladder_sample(uint16_t ladder, uint16_t btn) {
    stack.ladder_raw = ladder;
    stack.btn_raw = btn;
    if (ladder_count_filter_feed(&count_filter, &ladder_default_params, ladder)) {
        int old = stack.ladder;
        stack.ladder = count_filter.stable;
        stack.positions = stack.ladder >= 0 ? stack.ladder : 0;
        bus_event_t e = {BUS_EV_LADDER, 0, 0, false, ""};
        push_event(&e);
        if (stack.discovered && old != stack.ladder && stack.ladder >= 0) {
            stack.rescan_wanted = true;
        }
    }
    int pos = 0;
    bool plus = false;
    if (stack.ladder > 0 && ladder_button_filter_feed(&button_filter, &ladder_default_params, stack.ladder, btn, &pos,
                                                      &plus)) {
        bus_event_t e = {BUS_EV_PT_DIV, (uint8_t)pos, 0, plus, ""};
        push_event(&e);
    }
}

static void wait_ladder(uint32_t ms) {
    absolute_time_t until = make_timeout_time_ms(ms);
    while (!time_reached(until)) {
        uint16_t l, b;
        while (sampler_next_ladder(&l, &b)) {
            bus_ladder_sample(l, b);
        }
        power_watchdog_kick();
        sleep_ms(1);
    }
}

// ---------------------------------------------------------------- discovery
static void copy_name(char *dst, const uint8_t *src) {
    for (int i = 0; i < 4; i++) {
        char c = (char)src[i];
        dst[i] = (c >= 32 && c < 127) ? c : ' ';
    }
    dst[4] = 0;
    for (int i = 3; i >= 0 && dst[i] == ' '; i--) {
        dst[i] = 0;
    }
}

static void read_dsp_info(brick_t *b) {
    uint8_t v[2];
    if (reg_read(b->addr, REG_FW_MAJOR, v, 2)) {
        b->fw_major = v[0];
        b->fw_minor = v[1];
    }
    uint8_t sel[5];
    if (reg_read(b->addr, REG_EFFECT, sel, 5)) {  // 0x06-0x0A: effect, variant, division, position, load
        b->effect = sel[0];
        b->variant = sel[1];
        b->division = sel[2];
        b->load = sel[4];
    }
    uint8_t name[4];
    if (reg_read(b->addr, REG_EFFECT_NAME, name, 4)) {
        copy_name(b->name, name);
    }
    uint8_t st[2];
    if (reg_read(b->addr, REG_STATUS, st, 2)) {
        b->status = st[0];
        b->event_count = st[1];
    }
}

static bool assign_dsp(int p) {
    uint8_t addr = (uint8_t)(DSP_DEFAULT_ADDR + p);
    if (probe_dsp(addr)) {
        return true;  // kept its address from an earlier start (bricks keep it until power-off)
    }
    sel_release(p);
    sleep_ms(SEL_SETTLE_MS);  // the brick debounces SEL1 for 2 ms
    bool ok = false;
    if (probe_dsp(DSP_DEFAULT_ADDR)) {
        uint8_t w[2] = {REG_ADDRESS, addr};
        ok = i2c_wr(DSP_DEFAULT_ADDR, w, 2);
    }
    sel_low(p);
    sleep_ms(SEL_SETTLE_MS);
    return ok && probe_dsp(addr);
}

void bus_discover(void) {
    pt_phase = PT_IDLE;
    sel_all_low();
    for (int p = 1; p <= BUS_POSITIONS; p++) {
        memset(&stack.brick[p], 0, sizeof(stack.brick[p]));
    }
    wait_ladder(120);  // the count filter needs 50 ms of a steady reading
    int n = stack.ladder >= 0 ? stack.ladder : BUS_POSITIONS;  // no end cap: still look at every position

    // 1. DSP bricks, by position (ICD-3 address assignment), retried for 1 s
    absolute_time_t until = make_timeout_time_ms(ASSIGN_RETRY_MS);
    int pending = 0;
    for (int p = 1; p <= n; p++) {
        pending |= 1 << p;
    }
    do {
        for (int p = 1; p <= n; p++) {
            if ((pending & (1 << p)) && assign_dsp(p)) {
                pending &= ~(1 << p);
                brick_t *b = &stack.brick[p];
                b->kind = BRICK_DSP;
                b->addr = (uint8_t)(DSP_DEFAULT_ADDR + p);
                b->online = true;
                read_dsp_info(b);
            }
        }
        if (pending) {
            power_watchdog_kick();
            sleep_ms(50);
        }
    } while (pending && !time_reached(until));

    // 2. PT2399 bricks: a clock on CLK_COUNT while only their SEL is low; SYNC_OFF low so the DAC drives them
    sync_line(true);
    sleep_ms(5);
    int pt_positions[BUS_POSITIONS];
    int n_pt = 0;
    for (int p = 1; p <= n; p++) {
        if (stack.brick[p].kind == BRICK_NONE && count_edges_blocking(p, 10000) >= PT_PRESENT_EDGES) {
            pt_positions[n_pt++] = p;
        }
    }
    const uint8_t dacs[2] = {DAC_ECHO, DAC_DELAY};
    const brick_kind_t kinds[2] = {BRICK_ECHO, BRICK_DELAY};
    for (int d = 0; d < 2 && n_pt > 0; d++) {
        if (!probe_dac(dacs[d])) {
            continue;
        }
        // which position follows this DAC: measure every PT position at two codes
        uint32_t lo[BUS_POSITIONS] = {0}, hi[BUS_POSITIONS] = {0};
        dac_write(dacs[d], 400);
        sleep_ms(20);
        for (int i = 0; i < n_pt; i++) {
            lo[i] = count_edges_blocking(pt_positions[i], 10000);
        }
        dac_write(dacs[d], 3700);
        sleep_ms(20);
        for (int i = 0; i < n_pt; i++) {
            hi[i] = count_edges_blocking(pt_positions[i], 10000);
        }
        int best = -1;
        float best_change = 0.05f;
        for (int i = 0; i < n_pt; i++) {
            if (stack.brick[pt_positions[i]].kind != BRICK_NONE || lo[i] == 0) {
                continue;
            }
            float change = (float)(hi[i] > lo[i] ? hi[i] - lo[i] : lo[i] - hi[i]) / (float)lo[i];
            if (change > best_change) {
                best_change = change;
                best = i;
            }
        }
        if (best >= 0) {
            brick_t *b = &stack.brick[pt_positions[best]];
            b->kind = kinds[d];
            b->addr = dacs[d];
            b->online = true;
            strcpy(b->name, d == 0 ? "ECHO" : "DLAY");
            pt_servo_init(&b->servo);
            dac_write(dacs[d], b->servo.code);  // the servo's first calibration code
        } else {
            dac_write(dacs[d], 2048);
        }
    }
    sync_line(sync_on);

    // 3. whatever else the ladder counts
    for (int p = 1; p <= BUS_POSITIONS; p++) {
        brick_t *b = &stack.brick[p];
        if (b->kind == BRICK_NONE && p <= stack.positions) {
            b->kind = BRICK_UNKNOWN;
            strcpy(b->name, "?");
        }
    }
    tempo_dirty = 0x3E;  // positions 1-5
    stack.discovered = true;
    stack.rescan_wanted = false;

    printf("stack: ladder %d (raw %u),", stack.ladder, stack.ladder_raw);
    for (int p = 1; p <= BUS_POSITIONS; p++) {
        printf(" %d:%s", p, stack.brick[p].kind == BRICK_NONE ? "-" : stack.brick[p].name);
    }
    printf("\n");
}

// ---------------------------------------------------------------- tempo
void bus_set_tempo(float bpm, bool sync) {
    uint16_t old_x10 = (uint16_t)(tempo_bpm * 10.0f + 0.5f);
    uint16_t new_x10 = (uint16_t)(bpm * 10.0f + 0.5f);
    if (old_x10 != new_x10 || sync != sync_on) {
        tempo_dirty = 0x3E;
    }
    if (sync != sync_on) {
        sync_line(sync);
    }
    tempo_bpm = bpm;
    sync_on = sync;
    for (int p = 1; p <= BUS_POSITIONS; p++) {
        brick_t *b = &stack.brick[p];
        if (b->kind == BRICK_ECHO || b->kind == BRICK_DELAY) {
            int t = b->kind == BRICK_ECHO ? 0 : 1;
            float target = pt_target_ms(&b->servo, bpm, fx_divisions[pt_division[t]].beats);
            pt_servo_set_target(&b->servo, sync ? target : 0.0f);
        }
    }
}

void bus_set_pt_division(int type, uint8_t division) {
    if (type < 0 || type > 1 || division < 1 || division >= fx_division_count) {
        return;
    }
    pt_division[type] = division;
    bus_set_tempo(tempo_bpm, sync_on);  // new targets
}

bool bus_dsp_write(int position, uint8_t reg, uint8_t value) {
    if (position < 1 || position > BUS_POSITIONS || stack.brick[position].kind != BRICK_DSP) {
        return false;
    }
    uint8_t w[2] = {reg, value};
    bool ok = i2c_wr(stack.brick[position].addr, w, 2);
    last_refresh_ms[position] = 0;  // read the result back soon
    return ok;
}

// ---------------------------------------------------------------- poll steps
static bool send_tempo(int p) {
    brick_t *b = &stack.brick[p];
    uint16_t x10 = (uint16_t)(tempo_bpm * 10.0f + 0.5f);
    uint8_t w[3] = {REG_BPM_X10, (uint8_t)(x10 & 0xFF), (uint8_t)(x10 >> 8)};  // both bytes in one transaction
    uint8_t s[2] = {REG_SYNC, sync_on ? 1 : 0};
    return i2c_wr(b->addr, w, 3) && i2c_wr(b->addr, s, 2);
}

static void poll_dsp(int p, uint32_t now_ms) {
    brick_t *b = &stack.brick[p];
    uint8_t st[3];
    if (!reg_read(b->addr, REG_STATUS, st, 3)) {  // status, event counter, last event
        b->online = false;
        return;
    }
    b->online = true;
    b->status = st[0];
    if (st[1] != b->event_count) {
        b->event_count = st[1];
        uint8_t txt[4];
        bus_event_t e = {BUS_EV_DSP, (uint8_t)p, st[2], false, ""};
        if (reg_read(b->addr, REG_DISPLAY, txt, 4)) {
            copy_name(e.text, txt);
        }
        push_event(&e);
        last_refresh_ms[p] = 0;
    }
    if (now_ms - last_refresh_ms[p] >= DSP_REFRESH_MS) {
        last_refresh_ms[p] = now_ms;
        read_dsp_info(b);
    }
}

static brick_t *next_pt_to_measure(uint32_t now_ms) {
    if (!sync_on || tempo_bpm <= 0.0f) {
        return NULL;
    }
    for (int i = 1; i <= BUS_POSITIONS; i++) {
        int p = (pt_pos % BUS_POSITIONS) + 1;
        pt_pos = p;
        brick_t *b = &stack.brick[p];
        if ((b->kind == BRICK_ECHO || b->kind == BRICK_DELAY) && b->servo.state != PT_SERVO_FAULT) {
            bool due = !b->servo.on_target || b->servo.state != PT_SERVO_TRACK ||
                       now_ms - b->last_measure_ms >= PT_RECHECK_MS;
            if (due) {
                return b;
            }
        }
    }
    return NULL;
}

// returns true while a measurement is in progress (it owns the SEL lines)
static bool pt_step(uint32_t now_ms) {
    switch (pt_phase) {
        case PT_IDLE: {
            brick_t *b = next_pt_to_measure(now_ms);
            if (!b) {
                return false;
            }
            sel_isolate(pt_pos);
            pt_t0 = time_us_64();
            pt_phase = PT_SETTLE;
            return true;
        }
        case PT_SETTLE:
            if (time_us_64() - pt_t0 < PT_ISOLATE_US) {
                return true;
            }
            pwm_set_counter(pwm_slice, 0);
            pt_t0 = time_us_64();
            pt_phase = PT_COUNT;
            return true;
        case PT_COUNT: {
            uint64_t dt = time_us_64() - pt_t0;
            if (dt < PT_GATE_US) {
                return true;
            }
            uint32_t n = pwm_get_counter(pwm_slice);
            sel_all_low();
            pt_phase = PT_IDLE;
            brick_t *b = &stack.brick[pt_pos];
            b->last_measure_ms = now_ms;
            uint16_t before = b->servo.code;
            uint16_t code = pt_servo_measured(&b->servo, pt_delay_ms_from_count(n, (uint32_t)dt));
            if (code != before || b->servo.state == PT_SERVO_CAL_HIGH) {
                b->online = dac_write(dac_addr_of(b->kind), code);
            }
            return false;
        }
    }
    return false;
}

void bus_poll(uint32_t now_ms) {
    if (!stack.discovered) {
        return;
    }
    // a PT2399 measurement in progress owns the SEL lines: no other bus work until it ends (22 ms)
    if (pt_phase != PT_IDLE) {
        pt_step(now_ms);
        return;
    }
    if (now_ms - last_slot_ms < DSP_POLL_SLOT_MS) {
        return;
    }
    last_slot_ms = now_ms;

    if (now_ms - last_tempo_refresh_ms >= TEMPO_REFRESH_MS) {
        last_tempo_refresh_ms = now_ms;
        tempo_dirty = 0x3E;
    }
    // tempo first: one brick per slot
    for (int p = 1; p <= BUS_POSITIONS; p++) {
        if ((tempo_dirty & (1 << p)) == 0) {
            continue;
        }
        tempo_dirty &= (uint8_t)~(1 << p);
        if (stack.brick[p].kind == BRICK_DSP) {
            send_tempo(p);
            return;
        }
    }
    // then the PT2399 servo and the DSP event poll, alternating
    static bool pt_turn;
    pt_turn = !pt_turn;
    if (pt_turn && pt_step(now_ms)) {
        return;
    }
    for (int i = 0; i < BUS_POSITIONS; i++) {
        poll_pos = (poll_pos % BUS_POSITIONS) + 1;
        if (stack.brick[poll_pos].kind == BRICK_DSP) {
            poll_dsp(poll_pos, now_ms);
            return;
        }
    }
}
