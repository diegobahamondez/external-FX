// =============================================================================
//  gate_control.h  —  V2164D gate/chop rhythm generator
// =============================================================================
#pragma once
#include <stdint.h>

// Call once in setup()
void gateControlInit();

// Set the gate period (half-period of one beat = chop cycle duration).
//   period_ms: duration of one complete chop cycle in milliseconds
//              (= delay_ms for the gate division, e.g. 500 ms @ 120 BPM 1/4)
void setGatePeriod(uint16_t period_ms);

// Set gate duty cycle (how long gate stays CLOSED per cycle).
//   duty_pct: 0–100 (50 = half the cycle closed)
// Default: 50%
void setGateDuty(uint8_t duty_pct);

// Call every loop() — advances the gate timer state machine,
// toggles PWM duty cycle, and flashes the beat LED.
void gateControlTick();
