// =============================================================================
//  delay_control.h  —  PT2399 delay time control via PWM
// =============================================================================
#pragma once
#include <stdint.h>

// Channel identifiers
#define CHANNEL_ECHO   0
#define CHANNEL_DELAY  1

// Call once in setup()
void delayControlInit();

// Set a PT2399 delay time.
//   channel: CHANNEL_ECHO or CHANNEL_DELAY
//   delay_ms: target delay in milliseconds (will be clamped to achievable range)
void setDelayTime(uint8_t channel, uint16_t delay_ms);
