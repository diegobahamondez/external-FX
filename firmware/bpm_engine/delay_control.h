// =============================================================================
//  delay_control.h  —  PT2399 delay time control via MCP4131 digital pots
// =============================================================================
#pragma once
#include <stdint.h>

// Channel identifiers
#define CHANNEL_ECHO   0   // MCP4131 #1, CS = D10
#define CHANNEL_DELAY  1   // MCP4131 #2, CS = A1

// Call once in setup()
void delayControlInit();

// Set a PT2399 delay time.
//   channel: CHANNEL_ECHO or CHANNEL_DELAY
//   delay_ms: target delay in milliseconds (will be clamped to achievable range)
void setDelayTime(uint8_t channel, uint16_t delay_ms);

// Low-level: send a wiper position directly (0–128) to one MCP4131.
// Exposed for bench-testing; prefer setDelayTime() in production code.
void mcp4131SetWiper(uint8_t cs_pin, uint8_t wiper);
