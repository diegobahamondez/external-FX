// Control brick: master of the brick bus (docs/interfaces/ICD-1, ICD-3; docs/design/pt2399-bricks.md 4).
//
//   discovery   at start-up (and on "Rescan"): brick count from LADDER, DSP-brick addresses by position
//               (ICD-3), PT2399 bricks found by their clock on CLK_COUNT and matched to their DAC (0x62 / 0x63)
//   tempo       DSP bricks: registers 0x20-0x22; PT2399 bricks: SYNC_OFF low and the delay servo (DAC + count)
//   events      DSP bricks polled at 20 Hz (event counter); PT2399 DIV buttons read on BTN
//
// bus_poll() does at most one I2C transaction or one measurement step per call, so the main loop stays
// responsive (an I2C transaction can still be clock-stretched up to 50 ms by a DSP brick saving its settings).

#ifndef BUS_H
#define BUS_H

#include <stdbool.h>
#include <stdint.h>

#include "ladder.h"
#include "pt_servo.h"

#define BUS_POSITIONS 5

typedef enum {
    BRICK_NONE = 0,  // no brick at this position
    BRICK_UNKNOWN,   // the ladder counts a brick that answers nothing (no bus parts, or a fault)
    BRICK_DSP,
    BRICK_ECHO,      // PT2399 echo, DAC 0x62
    BRICK_DELAY,     // PT2399 delay, DAC 0x63
} brick_kind_t;

typedef struct {
    brick_kind_t kind;
    uint8_t addr;
    char name[5];  // DSP: effect short name (0x14-0x17); PT: "ECHO" / "DLAY"
    uint8_t effect, variant, division;  // DSP registers 0x06-0x08
    uint8_t status, load, event_count;
    uint8_t fw_major, fw_minor;
    bool online;
    pt_servo_t servo;  // PT bricks
    uint32_t last_measure_ms;
} brick_t;

typedef struct {
    int ladder;           // 0..5 bricks, or LADDER_NO_END_CAP / LADDER_TOO_MANY / LADDER_BETWEEN
    uint16_t ladder_raw, btn_raw;
    int positions;        // bricks the ladder counts (0 when it cannot tell)
    brick_t brick[BUS_POSITIONS + 1];  // [1..5]; [0] unused
    uint32_t i2c_errors;
    bool discovered;
    bool rescan_wanted;   // the ladder changed after discovery (an end cap plugged in)
} stack_info_t;

typedef enum {
    BUS_EV_DSP = 0,     // a DSP brick reported an event: text = what to show
    BUS_EV_PT_DIV,      // a DIV button of a PT2399 brick: plus = DIV+
    BUS_EV_LADDER,      // the ladder reading changed
} bus_event_kind_t;

typedef struct {
    uint8_t kind;
    uint8_t position;
    uint8_t event;  // ICD-3 event code (BUS_EV_DSP)
    bool plus;
    char text[5];
} bus_event_t;

void bus_init(bool sync_on);
void bus_discover(void);  // blocking, about 1-1.5 s; keeps the tempo settings
void bus_ladder_sample(uint16_t ladder, uint16_t btn);  // 1 kHz
void bus_poll(uint32_t now_ms);

// tempo for the whole stack; bpm 0 = none. sync = false releases SYNC_OFF (every brick runs from its knobs).
void bus_set_tempo(float bpm, bool sync);
// division index (ICD-3 table, 1..12) for a PT2399 type: 0 = echo, 1 = delay
void bus_set_pt_division(int type, uint8_t division);

bool bus_next_event(bus_event_t *e);
const stack_info_t *bus_stack(void);

// menu edits on a DSP brick (effect 0x06, variant 0x07, division 0x08). Returns false on a bus error.
bool bus_dsp_write(int position, uint8_t reg, uint8_t value);

#endif
