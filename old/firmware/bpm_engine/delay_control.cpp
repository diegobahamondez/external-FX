// =============================================================================
//  delay_control.cpp  —  PT2399 delay time control via PWM-driven current sink
// =============================================================================

#include "delay_control.h"
#include <Arduino.h>

#define PIN_DELAY_PWM  3  // D3 is Timer2 OC2B PWM output

// Convert delay_ms to Timer 2 OCR2B duty cycle value (0-255).
//
// Math:
//   The PT2399 delay time is set by Pin 6 resistance to GND:
//     delay_ms = 11.46 × R_eff_kohm + 29.7
//   Solve for R_eff_kohm:
//     R_eff_kohm = (delay_ms - 29.7) / 11.46
//
//   In our circuit:
//     R_eff = R23 / D_pwm = 4.7 kohm / (OCR2B / 255)
//     OCR2B = 255 × 4.7 / R_eff_kohm = 1198.5 / R_eff_kohm
//
//   Combining the two:
//     OCR2B = 1198.5 × 11.46 / (delay_ms - 29.7) = 13734.81 / (delay_ms - 29.7)
//
//   Let's do this in integer math to avoid float overhead on AVR:
//     den = delay_ms * 10 - 297
//     OCR2B = (137348 + den/2) / den
//
static uint8_t msToOCR(uint16_t delay_ms) {
    // Minimum delay (at 100% duty, R = 4.7k):
    // 11.46 * 4.7 + 29.7 = 83.56 ms -> use 84 ms
    if (delay_ms <= 84) return 255;
    
    // Maximum delay: PT2399 starts sounding degraded above 628 ms (R = 52.2k)
    // which corresponds to OCR2B ≈ 23.
    if (delay_ms > 628) delay_ms = 628;

    uint32_t num = 137348UL;
    uint32_t den = ((uint32_t)delay_ms * 10UL) - 297UL;
    
    // Rounding division:
    uint8_t ocr = (uint8_t)((num + (den / 2)) / den);
    return ocr;
}

void delayControlInit() {
    pinMode(PIN_DELAY_PWM, OUTPUT);

    // Configure Timer 2: Phase-Correct PWM, prescaler = 1 (31.25 kHz)
    // COM2B1 = 1 (Clear OC2B on compare match when up-counting, set when down-counting)
    // WGM20 = 1 (Phase-Correct PWM, TOP = 255)
    TCCR2A = _BV(COM2B1) | _BV(WGM20);
    TCCR2B = _BV(CS20); // prescaler = 1

    OCR2B = 0; // Default to 0% duty (maximum delay)
}

void setDelayTime(uint8_t channel, uint16_t delay_ms) {
    // We only control CHANNEL_DELAY via PWM. CHANNEL_ECHO has a mechanical pot.
    if (channel == CHANNEL_DELAY) {
        OCR2B = msToOCR(delay_ms);
    }
}
