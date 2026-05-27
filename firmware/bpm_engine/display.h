// =============================================================================
//  display.h  —  TM1637 4-digit 7-segment display driver wrapper
// =============================================================================
#pragma once
#include <stdint.h>

// Call once in setup(). Pins: DIO=D2, CLK=D3
void displayInit();

// Show BPM value (e.g., 120 → "  120", right-aligned, no leading zeros)
void displayBpm(uint16_t bpm);

// Briefly show division string for 1 second.
//   After 1 second, displayTick() will restore the BPM display.
void displayDelayDivision(uint8_t div_idx);
void displayGateDivision(uint8_t div_idx);

// Call every loop() — handles the timed return from division display to BPM.
void displayTick();
