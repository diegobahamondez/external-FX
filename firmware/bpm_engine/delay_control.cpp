// =============================================================================
//  delay_control.cpp  —  PT2399 delay time control via MCP4131 digital pots
//
//  Theory:
//    The PT2399's delay time is set by the resistance from Pin 6 to GND:
//      delay_ms ≈ 11.46 × R_kΩ + 29.7    (datasheet-derived linear model)
//
//    Solving for R:
//      R_kΩ = (delay_ms − 29.7) / 11.46
//
//    The MCP4131-503 has 129 steps (wiper 0–128) across 50 kΩ:
//      R_wiper_kΩ = (wiper / 128.0) × 50.0
//
//    Solving for wiper:
//      wiper = round( R_kΩ × 128 / 50 )
//
//    A 2.2 kΩ fixed series resistor sits between the wiper (P0W) and PT2399
//    Pin 6 to prevent latch-up.  This shifts the minimum achievable R by
//    2.2 kΩ, so the effective range is:
//      R_total = R_wiper + 2.2 kΩ
//
//    Delay range:
//      wiper=0  → R=2.2kΩ  → delay≈55 ms   (clamped minimum)
//      wiper=128→ R=52.2kΩ → delay≈628 ms  (clamped maximum)
//
//  SPI protocol (MCP4131):
//    Two bytes: [0x00][wiper_value]
//    MSB first. SCK idle LOW (CPOL=0), data valid on rising edge (CPHA=0).
//    SPI Mode 0,0. Max clock: 10 MHz.
// =============================================================================

#include "delay_control.h"
#include <Arduino.h>
#include <SPI.h>

// ---------------------------------------------------------------------------
// CS pin assignments
//   D10 = PB2 = Arduino digital pin 10  → MCP4131 #1 (Echo)
//   A1  = PC1 = Arduino analog pin 1    → MCP4131 #2 (Delay)
// ---------------------------------------------------------------------------
#define CS_ECHO   10
#define CS_DELAY  A1

// MCP4131 write command: address=0 (wiper 0), command=write (00), data byte follows
#define MCP4131_CMD_WRITE  0x00

// MCP4131-503E: 50 kΩ, 129 steps (wiper 0–128)
#define MCP4131_MAX_WIPER  128
#define MCP4131_MAX_KOHM   50

// Fixed series resistor between wiper and PT2399 Pin 6 [Ω → keep in Ω to avoid float]
// 2.2 kΩ → 2200 Ω
#define SERIES_R_OHM  2200

// SPI settings for MCP4131: max 10 MHz, Mode 0,0, MSB first
static const SPISettings MCP4131_SPI(4000000, MSBFIRST, SPI_MODE0);

// ---------------------------------------------------------------------------
// Internal helpers
// ---------------------------------------------------------------------------

// Convert delay_ms to wiper position (0–128).
// Returns clamped result.
static uint8_t msToWiper(uint16_t delay_ms) {
    // Minimum achievable delay with wiper=0 (only series R in path):
    // delay_min ≈ 11.46 × 2.2 + 29.7 ≈ 54.9 ms  (use 55 ms)
    // Maximum with wiper=128: 11.46 × 52.2 + 29.7 ≈ 628 ms
    if (delay_ms < 55)  delay_ms = 55;
    if (delay_ms > 628) delay_ms = 628;

    // Solve for R_wiper (the digipot's contribution only, excluding series R):
    //   delay_ms = 11.46 × (R_wiper_kΩ + 2.2) + 29.7
    //   R_wiper_kΩ = (delay_ms − 29.7 − 11.46×2.2) / 11.46
    //              = (delay_ms − 29.7 − 25.212) / 11.46
    //              = (delay_ms − 54.912) / 11.46
    //
    // Use integer arithmetic (×1000 to avoid floats):
    //   R_wiper_ohm × 1000 ≈ (delay_ms − 55) × 1000000 / 11460
    //
    // wiper = R_wiper_ohm × 128 / 50000
    //       = (delay_ms − 55) × 1000000 × 128 / (11460 × 50000)
    //       = (delay_ms − 55) × 128000000L / 573000000L
    //
    // Simplified: wiper ≈ (delay_ms − 55) × 128 / 573

    if (delay_ms <= 55) return 0;

    uint32_t numerator = (uint32_t)(delay_ms - 55) * 128UL;
    uint8_t wiper = (uint8_t)(numerator / 573);   // 573 = 11.46 × 50

    if (wiper > MCP4131_MAX_WIPER) wiper = MCP4131_MAX_WIPER;
    return wiper;
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void mcp4131SetWiper(uint8_t cs_pin, uint8_t wiper) {
    if (wiper > MCP4131_MAX_WIPER) wiper = MCP4131_MAX_WIPER;

    SPI.beginTransaction(MCP4131_SPI);
    digitalWrite(cs_pin, LOW);
    SPI.transfer(MCP4131_CMD_WRITE);   // command byte: write to wiper 0
    SPI.transfer(wiper);               // data byte: wiper position
    digitalWrite(cs_pin, HIGH);
    SPI.endTransaction();
}

void delayControlInit() {
    pinMode(CS_ECHO,  OUTPUT);
    pinMode(CS_DELAY, OUTPUT);
    digitalWrite(CS_ECHO,  HIGH);   // deselect both (active-low CS)
    digitalWrite(CS_DELAY, HIGH);

    // Set both digipots to ~120 BPM, 1/4 division = 500 ms
    // wiper for 500 ms ≈ (500−55)×128/573 ≈ 99
    mcp4131SetWiper(CS_ECHO,  msToWiper(500));
    mcp4131SetWiper(CS_DELAY, msToWiper(500));
}

void setDelayTime(uint8_t channel, uint16_t delay_ms) {
    uint8_t wiper = msToWiper(delay_ms);
    uint8_t cs    = (channel == CHANNEL_ECHO) ? CS_ECHO : CS_DELAY;
    mcp4131SetWiper(cs, wiper);
}
