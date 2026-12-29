// DSP brick: the panel LED (GP25). Standalone the LED is the only display (docs/stack-interface.md 6a):
// N blinks = effect N after every change and at power-up, then back to its normal use.

#ifndef LED_H
#define LED_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    LED_NORMAL_ON = 0,  // running
    LED_NORMAL_TEMPO,   // short dark gaps at the tempo (rate only, not phase-locked to the beat)
    LED_FAULT,          // fast blink: codec missing or no audio clock
} led_normal_t;

void led_init(void);
void led_poll_1ms(void);

void led_set_normal(led_normal_t mode, float bpm);
void led_blink_code(int n);        // n blinks once, then back to normal
void led_blink_code_repeat(int n); // n blinks repeated until led_blink_code() / led_stop_code() (effect select)
void led_stop_code(void);
void led_ack(void);                // one short dark flash: a button press was taken

#endif
