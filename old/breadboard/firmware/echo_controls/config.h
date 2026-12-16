// =============================================================================
//  config.h  -  pins, backends and calibration for the echo-controls firmware
// =============================================================================
//  One sketch, two targets:
//    * Arduino Mega 2560 on the breadboard (old/breadboard/kicad/echo_controls_bb)
//    * Arduino UNO under the real control board + echo shield (docs/stack-interface.md)
//  The target is picked from the board selected in the Arduino IDE.
//  Everything that differs between the two lives in this file and in the three
//  backend modules (panel, display, delay_time). The tempo / division / sync logic
//  in echo_controls.ino is the same for both.
// =============================================================================
#pragma once
#include <Arduino.h>

#if defined(__AVR_ATmega2560__)
  #define TARGET_BREADBOARD_MEGA 1
#else
  #define TARGET_BREADBOARD_MEGA 0
#endif

// ---- Stack pins: the same numbers on the Mega and on the UNO -----------------
static const uint8_t PIN_TAP        = 2;   // TAP button, active low, INT on both boards
static const uint8_t PIN_SYNC_OFF   = 4;   // HIGH = TIME pot sets the delay, LOW = Arduino sets it
static const uint8_t PIN_TEMPO      = A0;  // TEMPO pot (stack: DELAY_POT)
static const uint8_t PIN_TM1637_CLK = 8;
static const uint8_t PIN_TM1637_DIO = 12;
// Reserved, not used yet: D3 SYNC_IN, D5 delay clock count, D6 CLK_OFF echo, D7 CLK_OFF delay, A3 BPM envelope.

// ---- Panel bit layout = MCP23017 registers (stack-interface 7) ---------------
//  On the Mega these bits are PORTA (D22..D29) and PORTC (D30 = PC7, D37 = PC0),
//  so the same masks work for both backends.
#define BTN_ECHO_DIV_UP   0   // GPA0
#define BTN_ECHO_DIV_DN   1   // GPA1
#define BTN_DELAY_DIV_UP  2   // GPA2
#define BTN_DELAY_DIV_DN  3   // GPA3
#define BTN_SYNC          4   // GPA4
#define BTN_AUTO          5   // GPA5
#define BTN_SPARE         6   // GPA6
#define LEDA_SYNC         7   // GPA7 (output only on the MCP23017)
#define LEDB_AUTO         0   // GPB0
#define LEDB_BEAT         7   // GPB7
static const uint8_t PANEL_INPUT_MASK = 0x7F;   // GPA0..GPA6

// ---- Backends -------------------------------------------------------------------
#if TARGET_BREADBOARD_MEGA
  #define PANEL_MEGA_PORTS     1   // buttons/LEDs straight on PORTA / PORTC
  #define DELAY_DIGIPOT_CHAIN  1   // 4 x MCP4151 in series on PT2399 pin 6
  #define USE_TM1637           0   // set to 1 once a TM1637 module is wired to D8 / D12
#else
  #define PANEL_MEGA_PORTS     0   // MCP23017 at 0x20 over I2C
  #define DELAY_DIGIPOT_CHAIN  0   // echo shield: MCP4725 at 0x62 + current sink
  #define USE_TM1637           1
#endif
static const uint8_t MCP23017_ADDR = 0x20;
static const uint8_t ECHO_DAC_ADDR = 0x62;

// ---- Digipot chain (breadboard) ------------------------------------------------
static const uint8_t PIN_DP_CS      = 53;      // Mega SS. SPI: D51 MOSI, D52 SCK
static const uint8_t DP_COUNT       = 4;       // MCP4151 in series, one shared CS
static const float   DP_SERIES_OHM  = 2000.0;  // R14 between pin 6 and the chain
static const float   DP_RW_OHM      = 75.0;    // wiper resistance per chip (typ.)
static const float   DP_RAB_DEFAULT = 10000.0; // per chip; measure yours, +-20 %

// ---- PT2399: delay against pin-6 resistance ------------------------------------
//  t_ms = PT_MS_PER_KOHM * R_kohm + PT_MS_OFFSET  (fit from the May firmware,
//  agrees with Electric Druid's PT2399 figures: 50 k ~ 600 ms, 0.46 k ~ 35 ms).
//  Adjust with the serial command "cal" after listening / measuring.
static const float PT_MS_PER_KOHM_DEFAULT = 11.46;
static const float PT_MS_OFFSET_DEFAULT   = 29.7;
static const float PT_PIN6_VOLTS          = 2.5;   // used by the echo DAC backend

// ---- Echo shield current sink (control-board target) ---------------------------
//  MCP4725 -> 22k / 10k divider -> MCP6001 + MMBT3904, 2k emitter resistor.
static const float SINK_DIVIDER   = 10.0 / 32.0;
static const float SINK_EMITTER_R = 2000.0;

// ---- Tempo ---------------------------------------------------------------------
static const float    BPM_MIN          = 40.0;
static const float    BPM_MAX          = 240.0;
static const float    BPM_DEFAULT      = 120.0;
static const uint32_t TAP_TIMEOUT_MS   = 2000;   // a longer gap starts a new tap sequence
static const uint8_t  TAP_AVERAGE      = 4;      // intervals averaged
static const uint16_t TAP_REARM_MS     = 30;     // button must be released this long before the next tap
static const uint16_t POT_DEADBAND     = 12;     // ADC counts the TEMPO pot must move to take over from TAP
static const uint16_t BEAT_LED_MS      = 60;
static const uint16_t DIV_SHOW_MS      = 1200;   // display shows a division this long after a DIV press
