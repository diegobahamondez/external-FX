// DSP brick: I2C slave on the stack bus.
//
// Address assignment (docs/stack-interface.md 6a): every DSP brick boots at 0x30 but only listens while its own
// SEL1 (GP6) is high. The control brick raises one SEL line at a time; the brick that answers at 0x30 is told
// its address (0x30 + position) through REG_ADDRESS and keeps it until power-off. Several DSP bricks can thus
// share the bus. With SEL1 low (standalone, pulled down by R51) the brick never drives the bus.

#include "stack_i2c.h"

#include <string.h>

#include "board.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/sync.h"
#include "pico/i2c_slave.h"

#define STACK_I2C_HZ 100000
#define SEL_STABLE_MS 2
#define MAX_WRITE 8

static volatile uint8_t regs[REG_COUNT];

// transaction state (interrupt)
static uint8_t ptr;
static bool have_ptr;
static uint8_t wstart;
static uint8_t wbuf[MAX_WRITE];
static uint8_t wlen;

// results for the main loop
static volatile uint8_t pending_address;
static volatile bool tempo_pending;
static volatile uint16_t tempo_x10;
static volatile bool sync_on = true;
static volatile uint16_t write_flags;  // bit = register written (EFFECT / VARIANT / DIVISION)
static volatile uint8_t write_values[3];

// gating
static bool enabled;
static bool assigned;
static bool sel_last;
static uint32_t sel_stable_ms;

static int write_slot(uint8_t reg) {
    switch (reg) {
        case REG_EFFECT:
            return 0;
        case REG_VARIANT:
            return 1;
        case REG_DIVISION:
            return 2;
        default:
            return -1;
    }
}

static void commit_write(void) {
    for (uint8_t i = 0; i < wlen; i++) {
        uint8_t reg = (uint8_t)(wstart + i);
        uint8_t v = wbuf[i];
        int slot = write_slot(reg);
        if (slot >= 0) {
            write_values[slot] = v;
            write_flags |= (uint16_t)(1u << slot);
        } else if (reg == REG_BPM_X10) {
            tempo_x10 = (uint16_t)((tempo_x10 & 0xFF00u) | v);
        } else if (reg == REG_BPM_X10 + 1) {
            tempo_x10 = (uint16_t)((tempo_x10 & 0x00FFu) | ((uint16_t)v << 8));
            tempo_pending = true;
        } else if (reg == REG_SYNC) {
            sync_on = v != 0;
            tempo_pending = true;
        } else if (reg == REG_ADDRESS) {
            if (!assigned && gpio_get(PIN_SEL1) && v > STACK_I2C_DEFAULT_ADDR && v <= STACK_I2C_DEFAULT_ADDR + 5) {
                pending_address = v;
            }
        }
    }
}

static void slave_handler(i2c_inst_t *i2c, i2c_slave_event_t event) {
    switch (event) {
        case I2C_SLAVE_RECEIVE: {
            uint8_t b = i2c_read_byte_raw(i2c);
            if (!have_ptr) {
                ptr = b;
                wstart = b;
                wlen = 0;
                have_ptr = true;
            } else {
                if (wlen < MAX_WRITE) {
                    wbuf[wlen++] = b;
                }
                ptr++;
            }
            break;
        }
        case I2C_SLAVE_REQUEST:
            i2c_write_byte_raw(i2c, ptr < REG_COUNT ? regs[ptr] : 0);
            ptr++;
            break;
        case I2C_SLAVE_FINISH:
            if (wlen) {
                commit_write();
            }
            wlen = 0;
            have_ptr = false;
            break;
        default:
            break;
    }
}

static void slave_enable(uint8_t addr) {
    i2c_init(STACK_I2C, STACK_I2C_HZ);
    i2c_slave_init(STACK_I2C, addr, slave_handler);
    enabled = true;
}

static void slave_disable(void) {
    i2c_slave_deinit(STACK_I2C);
    i2c_deinit(STACK_I2C);
    enabled = false;
}

void stack_i2c_init(void) {
    memset((void *)regs, 0, sizeof(regs));
    regs[REG_ID] = STACK_ID;
    regs[REG_FW_MAJOR] = FW_VERSION_MAJOR;
    regs[REG_FW_MINOR] = FW_VERSION_MINOR;

    gpio_init(PIN_SEL1);
    gpio_set_dir(PIN_SEL1, GPIO_IN);
    gpio_disable_pulls(PIN_SEL1);  // R50 / R51 divider sets the level
    gpio_set_function(PIN_STACK_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_STACK_SCL, GPIO_FUNC_I2C);  // 10k pull-ups on this side of the shifters
}

void stack_i2c_poll_1ms(void) {
    if (pending_address) {
        uint8_t addr = pending_address;
        pending_address = 0;
        slave_disable();
        slave_enable(addr);
        assigned = true;
        regs[REG_POSITION] = (uint8_t)(addr - STACK_I2C_DEFAULT_ADDR);
        regs[REG_STATUS] |= STATUS_ASSIGNED;
        return;
    }
    if (assigned) {
        return;
    }
    bool sel = gpio_get(PIN_SEL1);
    if (sel != sel_last) {
        sel_last = sel;
        sel_stable_ms = 0;
        return;
    }
    if (sel_stable_ms < SEL_STABLE_MS) {
        sel_stable_ms++;
        return;
    }
    if (sel && !enabled) {
        slave_enable(STACK_I2C_DEFAULT_ADDR);
    } else if (!sel && enabled) {
        slave_disable();
    }
}

void stack_i2c_set_status(uint8_t status_bits) {
    regs[REG_STATUS] = (uint8_t)(status_bits | (assigned ? STATUS_ASSIGNED : 0));
}

static void put_text(uint8_t reg, const char *s) {
    for (int i = 0; i < 4; i++) {
        char c = (s && *s) ? *s++ : ' ';
        regs[reg + i] = (uint8_t)c;
    }
}

void stack_i2c_set_selection(uint8_t effect_1based, uint8_t variant, uint8_t division, const char *effect_name) {
    regs[REG_EFFECT] = effect_1based;
    regs[REG_VARIANT] = variant;
    regs[REG_DIVISION] = division;
    put_text(REG_EFFECT_NAME, effect_name);
}

void stack_i2c_set_knobs(const float knob[4]) {
    for (int i = 0; i < 4; i++) {
        regs[REG_KNOBS + i] = (uint8_t)(knob[i] * 255.0f + 0.5f);
    }
}

void stack_i2c_set_load(uint8_t pct) {
    regs[REG_LOAD] = pct;
}

void stack_i2c_report_event(uint8_t event, const char *display) {
    put_text(REG_DISPLAY, display);
    regs[REG_EVENT] = event;
    regs[REG_EVENT_COUNT] = (uint8_t)(regs[REG_EVENT_COUNT] + 1);
}

bool stack_i2c_take_tempo(float *bpm, bool *sync) {
    if (!tempo_pending) {
        return false;
    }
    tempo_pending = false;
    *bpm = (float)tempo_x10 / 10.0f;
    *sync = sync_on;
    return true;
}

bool stack_i2c_take_write(uint8_t reg, uint8_t *value) {
    int slot = write_slot(reg);
    if (slot < 0 || !(write_flags & (1u << slot))) {
        return false;
    }
    uint32_t irq = save_and_disable_interrupts();
    write_flags &= (uint16_t)~(1u << slot);
    *value = write_values[slot];
    restore_interrupts(irq);
    return true;
}

uint8_t stack_i2c_position(void) {
    return regs[REG_POSITION];
}
