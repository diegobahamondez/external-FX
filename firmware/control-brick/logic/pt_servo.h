// Control brick: delay servo of a PT2399 brick (echo 0x62, delay 0x63; docs/design/pt2399-bricks.md section 4).
//
// The control brick cannot compute the DAC code for a delay: the PT2399's clock depends on the brick's analog
// parts and drifts with temperature. It measures instead. With SYNC_OFF low the brick's MCP4725 sets the clock;
// the brick's /16 divider puts the clock on CLK_COUNT while its SEL (CLK_OFF) is low, and the control brick
// counts the edges for a gate time:
//
//   f_CLK = 16 x count / gate,   delay = 683.21 ms / f_CLK(MHz)    (PT2399 datasheet; echo v1 note on U4)
//
// The servo first measures two codes to learn the direction and range, then moves the code by secant steps
// until the delay is within 0.3 % of the target, and re-checks it every second.
//
// Portable C, host-tested against a simulated brick.

#ifndef PT_SERVO_H
#define PT_SERVO_H

#include <stdbool.h>
#include <stdint.h>

#define PT_DAC_MAX 4095
#define PT_CLK_DIVIDER 16.0f        // the brick's divider on CLK_COUNT (echo v1: U4 Q3)
#define PT2399_MS_TIMES_MHZ 683.21f // PT2399 delay x clock

typedef enum {
    PT_SERVO_CAL_LOW = 0,  // measuring the first calibration code
    PT_SERVO_CAL_HIGH,     // the second
    PT_SERVO_TRACK,        // following the target
    PT_SERVO_FAULT,        // no clock, or the clock does not move with the DAC
} pt_servo_state_t;

typedef struct {
    pt_servo_state_t state;
    uint16_t code;          // DAC code now applied
    // calibration
    uint16_t cal_code[2];
    float cal_ms[2];
    float min_ms, max_ms;   // reachable delays
    // secant memory
    uint16_t last_code;
    float last_ms;
    bool have_last;
    float slope;            // ms per code, from the calibration, refined
    // result
    float target_ms;
    float measured_ms;
    bool on_target;
    uint8_t settled;        // measurements in a row on target
} pt_servo_t;

void pt_servo_init(pt_servo_t *s);

// delay for a count of CLK_COUNT edges in gate_us (0 when no clock)
float pt_delay_ms_from_count(uint32_t count, uint32_t gate_us);

// the target delay for a tempo and a division length in beats, halved (or doubled) into the brick's range
float pt_target_ms(const pt_servo_t *s, float bpm, float beats);

void pt_servo_set_target(pt_servo_t *s, float target_ms);

// A measurement of the delay at the current code (0 = no clock). Returns the next DAC code to write
// (it may be the same).
uint16_t pt_servo_measured(pt_servo_t *s, float measured_ms);

#endif
