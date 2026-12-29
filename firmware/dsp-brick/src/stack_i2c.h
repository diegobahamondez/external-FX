// DSP brick: I2C slave on the stack bus (I2C0, GP4 / GP5 through the BSS138 level shifters).
// Register map and the address-assignment sequence: docs/interfaces/ICD-3-dsp-brick-i2c.md (proposed 16 Dec 2026).

#ifndef STACK_I2C_H
#define STACK_I2C_H

#include <stdbool.h>
#include <stdint.h>

// ---- registers (8-bit pointer, auto-increment; 16-bit values little-endian)
enum {
    REG_ID = 0x00,           // R  0xD5 = DSP brick
    REG_FW_MAJOR = 0x01,     // R
    REG_FW_MINOR = 0x02,     // R
    REG_STATUS = 0x03,       // R  STATUS_* bits
    REG_EVENT_COUNT = 0x04,  // R  +1 at every event: the control brick polls this
    REG_EVENT = 0x05,        // R  last EVENT_*
    REG_EFFECT = 0x06,       // RW effect number, 1-based (write = select it, as the panel would)
    REG_VARIANT = 0x07,      // RW variant, 0-based
    REG_DIVISION = 0x08,     // RW division index (0 = FREE)
    REG_POSITION = 0x09,     // R  stack position 1-5, 0 = not assigned
    REG_LOAD = 0x0A,         // R  audio core load, percent
    REG_DISPLAY = 0x10,      // R  4 ASCII: what to show after an event ("rEv", "PLAt", "1-8")
    REG_EFFECT_NAME = 0x14,  // R  4 ASCII: current effect's short name
    REG_KNOBS = 0x18,        // R  4 bytes: knob positions 0-255
    REG_BPM_X10 = 0x20,      // W  16-bit tempo x 10 (1240 = 124.0 BPM), 0 = no tempo. Applied when 0x21 is written
    REG_SYNC = 0x22,         // W  1 = follow the tempo (default), 0 = free (knob 4 sets the time)
    REG_ADDRESS = 0x2F,      // W  new address 0x31-0x35; accepted only while this brick's SEL1 is high
    REG_COUNT = 0x30,
};

#define STACK_ID 0xD5

enum {
    STATUS_CODEC_OK = 1u << 0,
    STATUS_AUDIO_RUNNING = 1u << 1,
    STATUS_SELECTING = 1u << 2,
    STATUS_TEMPO = 1u << 3,     // a tempo is set and followed
    STATUS_ASSIGNED = 1u << 4,
};

enum {
    EVENT_NONE = 0,
    EVENT_DIV_MINUS = 1,
    EVENT_DIV_PLUS = 2,
    EVENT_VARIANT = 3,       // short press of both: plate / hall ...
    EVENT_SELECT_START = 4,  // both held 2 s
    EVENT_SELECT_STEP = 5,   // DIV- / DIV+ while selecting
    EVENT_EFFECT = 6,        // effect confirmed (pause, or set over I2C)
};

void stack_i2c_init(void);
void stack_i2c_poll_1ms(void);

// state the control brick reads
void stack_i2c_set_status(uint8_t status_bits);
void stack_i2c_set_selection(uint8_t effect_1based, uint8_t variant, uint8_t division, const char *effect_name);
void stack_i2c_set_knobs(const float knob[4]);
void stack_i2c_set_load(uint8_t pct);
void stack_i2c_report_event(uint8_t event, const char *display);

// commands from the control brick (main loop takes them)
bool stack_i2c_take_tempo(float *bpm, bool *sync);
bool stack_i2c_take_write(uint8_t reg, uint8_t *value);  // REG_EFFECT / REG_VARIANT / REG_DIVISION
uint8_t stack_i2c_position(void);

#endif
