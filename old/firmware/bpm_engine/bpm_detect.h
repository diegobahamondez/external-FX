// =============================================================================
//  bpm_detect.h  —  Tap tempo BPM detection
// =============================================================================
#pragma once
#include <stdint.h>

// Call once in setup()
void bpmDetectInit();

// Call every loop().
//   pin: the tap button pin number (INPUT_PULLUP, active-low)
//   Returns true if a new BPM value is ready (4 taps accumulated).
bool bpmDetectUpdate(uint8_t pin);

// Returns the last computed BPM value (60–200, clamped).
uint16_t bpmDetectGet();

// Debounced button edge-detect for division buttons.
//   Returns true on the rising edge of a button press (one trigger per press).
bool buttonCycled(uint8_t pin);
