// =============================================================================
//  delay_time.h  -  sets the echo's PT2399 delay while SYNC is on
// =============================================================================
//  Breadboard: 4 x MCP4151 in series on pin 6 (open loop, calibrated by "cal"/"rab").
//  Control board: echo shield MCP4725 at 0x62 driving its current sink (open loop
//  for now; the D5 clock-count loop replaces it once the echo board is here).
// =============================================================================
#pragma once
#include <Arduino.h>

void  delayBegin();
void  delayEngage(bool on);          // on = Arduino drives the delay (SYNC on), off = TIME pot
float delaySetMs(float ms);          // returns the delay actually set (clamped to the range)
float delayMinMs();
float delayMaxMs();
void  delaySetRaw(uint16_t code);    // digipot code 0..256 / DAC code 0..4095, for calibration
void  delaySetCalibration(float msPerKohm, float msOffset);
void  delaySetRab(float ohms);       // digipot only: measured resistance of one chip
void  delayPrintStatus(Stream &out);
