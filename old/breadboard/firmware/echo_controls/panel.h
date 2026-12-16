// =============================================================================
//  panel.h  -  buttons and LEDs, MCP23017 register layout on both targets
// =============================================================================
#pragma once
#include <Arduino.h>

void    panelBegin();
uint8_t panelPressed();                 // debounced press events since last call, one bit per GPA button
void    panelSetLed(uint8_t which, bool on);   // which: PANEL_LED_SYNC / _AUTO / _BEAT
void    panelService();                 // call every loop (polls every 5 ms)

enum : uint8_t { PANEL_LED_SYNC = 0, PANEL_LED_AUTO = 1, PANEL_LED_BEAT = 2 };
