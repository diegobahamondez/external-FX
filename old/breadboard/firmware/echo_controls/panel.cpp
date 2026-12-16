// =============================================================================
//  panel.cpp
// =============================================================================
//  Both backends expose the same two 8-bit ports:
//    A: GPA0..GPA6 buttons (active low, internal pull-ups), GPA7 SYNC LED
//    B: GPB0 AUTO LED, GPB7 BEAT LED
//  Mega:     A = PORTA (D22..D29), B = PORTC bits 0 and 7 (D37, D30)
//  Control:  MCP23017 at 0x20, IOCON.BANK = 0, INT pins unused (polled)
// =============================================================================
#include "panel.h"
#include "config.h"

#if !PANEL_MEGA_PORTS
  #include <Wire.h>
  // MCP23017 registers, IOCON.BANK = 0
  static const uint8_t REG_IODIRA = 0x00;
  static const uint8_t REG_IODIRB = 0x01;
  static const uint8_t REG_GPPUA  = 0x0C;
  static const uint8_t REG_GPIOA  = 0x12;
  static const uint8_t REG_OLATA  = 0x14;
  static const uint8_t REG_OLATB  = 0x15;

  static void mcpWrite(uint8_t reg, uint8_t value) {
      Wire.beginTransmission(MCP23017_ADDR);
      Wire.write(reg);
      Wire.write(value);
      Wire.endTransmission();
  }
  static uint8_t mcpRead(uint8_t reg) {
      Wire.beginTransmission(MCP23017_ADDR);
      Wire.write(reg);
      Wire.endTransmission(false);
      Wire.requestFrom(MCP23017_ADDR, (uint8_t)1);
      return Wire.available() ? Wire.read() : 0xFF;   // no chip: nothing pressed
  }
#endif

static uint8_t latchA = 0;     // output bits of port A (only bit 7 used)
static uint8_t latchB = 0;
static uint8_t stable = PANEL_INPUT_MASK;   // debounced input state, 1 = released
static uint8_t last1  = PANEL_INPUT_MASK;
static uint8_t last2  = PANEL_INPUT_MASK;
static uint8_t events = 0;
static uint32_t lastPollMs = 0;

static uint8_t readA() {
#if PANEL_MEGA_PORTS
    return PINA;
#else
    return mcpRead(REG_GPIOA);
#endif
}

static void writeA() {
#if PANEL_MEGA_PORTS
    PORTA = PANEL_INPUT_MASK | (latchA & 0x80);   // keep the pull-ups on GPA0..6
#else
    mcpWrite(REG_OLATA, latchA & 0x80);
#endif
}

static void writeB() {
#if PANEL_MEGA_PORTS
    PORTC = (PORTC & 0x7E) | (latchB & 0x81);
#else
    mcpWrite(REG_OLATB, latchB);
#endif
}

void panelBegin() {
#if PANEL_MEGA_PORTS
    DDRA = 0x80;                    // PA0..PA6 in, PA7 out
    PORTA = PANEL_INPUT_MASK;       // pull-ups
    DDRC |= 0x81;                   // PC0, PC7 out
    PORTC &= 0x7E;
#else
    Wire.begin();
    Wire.setClock(100000);
    mcpWrite(REG_IODIRA, PANEL_INPUT_MASK);   // GPA7 output
    mcpWrite(REG_GPPUA, PANEL_INPUT_MASK);
    mcpWrite(REG_IODIRB, 0x7E);               // GPB0, GPB7 outputs
#endif
    writeA();
    writeB();
}

void panelService() {
    uint32_t now = millis();
    if (now - lastPollMs < 5) {
        return;
    }
    lastPollMs = now;
    uint8_t raw = readA() & PANEL_INPUT_MASK;
    // a bit changes state only after three equal samples (15 ms)
    uint8_t agree = ~(raw ^ last1) & ~(raw ^ last2) & PANEL_INPUT_MASK;
    uint8_t next = (stable & ~agree) | (raw & agree);
    events |= stable & ~next;       // 1 -> 0 = pressed
    stable = next;
    last2 = last1;
    last1 = raw;
}

uint8_t panelPressed() {
    uint8_t e = events;
    events = 0;
    return e;
}

void panelSetLed(uint8_t which, bool on) {
    switch (which) {
        case PANEL_LED_SYNC:
            latchA = on ? (latchA | _BV(LEDA_SYNC)) : (latchA & ~_BV(LEDA_SYNC));
            writeA();
            break;
        case PANEL_LED_AUTO:
            latchB = on ? (latchB | _BV(LEDB_AUTO)) : (latchB & ~_BV(LEDB_AUTO));
            writeB();
            break;
        case PANEL_LED_BEAT:
            latchB = on ? (latchB | _BV(LEDB_BEAT)) : (latchB & ~_BV(LEDB_BEAT));
            writeB();
            break;
    }
}
