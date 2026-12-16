// =============================================================================
//  display.h  -  BPM / division readout: Serial always, TM1637 when USE_TM1637
// =============================================================================
#pragma once
#include <Arduino.h>

void displayBegin();
void displayBpm(float bpm);
void displayDivision(char effect, uint8_t index);   // effect 'E' (echo) or 'd' (delay)
void displayService();                               // returns to BPM after DIV_SHOW_MS
