// =============================================================================
//  display.cpp  —  TM1637 4-digit 7-segment display driver wrapper
//
//  The TM1637 module uses a custom 2-wire serial protocol (not I2C).
//  Rather than requiring an external library, this file implements a minimal
//  bit-bang driver directly.
//
//  Protocol summary:
//    - START: DIO goes LOW while CLK is HIGH
//    - STOP:  DIO goes HIGH while CLK is HIGH
//    - Each byte: 8 bits LSB-first, then ACK (DIO input, expect LOW)
//    - Command sequence:
//        1. Write mode command (0x40 = auto-increment address)
//        2. Set starting address (0xC0 = digit 0)
//        3. Send 4 segment bytes
//        4. Display control command (0x8F = max brightness, on)
//
//  Segment encoding (7-segment, bit = segment):
//    Bit 0 = A (top)
//    Bit 1 = B (top-right)
//    Bit 2 = C (bottom-right)
//    Bit 3 = D (bottom)
//    Bit 4 = E (bottom-left)
//    Bit 5 = F (top-left)
//    Bit 6 = G (middle)
//    Bit 7 = DP (decimal point, not used here)
//
//  Digits 0–9 and blanks are pre-computed in the table below.
// =============================================================================

#include "display.h"
#include <Arduino.h>

#define TM_DIO  2
#define TM_CLK  8

#define DISPLAY_DIV_TIMEOUT_MS  1000

// 7-segment encodings for digits 0–9 and blank
static const uint8_t SEG_DIGITS[10] = {
//  gfedcba
    0b00111111, // 0
    0b00000110, // 1
    0b01011011, // 2
    0b01001111, // 3
    0b01100110, // 4
    0b01101101, // 5
    0b01111101, // 6
    0b00000111, // 7
    0b01111111, // 8
    0b01101111, // 9
};
static const uint8_t SEG_BLANK = 0x00;

// Custom glyphs for division labels (4 digits each):
//   "1/4 " → { '1', '/', '4', ' ' }
//   "1/2 " → { '1', '/', '2', ' ' }
//   "3/4 " → { '3', '/', '4', ' ' }
// '/' glyph: segments B + F = 0b01000010 = 0x42
static const uint8_t SEG_SLASH = 0b01000010;

// Segments for Delay note divisions: 1/1, 3/4, 1/2, 1/4, 1/16
static const uint8_t SEG_DELAY_DIVS[5][4] = {
    { SEG_DIGITS[1], SEG_SLASH, SEG_DIGITS[1], SEG_BLANK },    // 1/1
    { SEG_DIGITS[3], SEG_SLASH, SEG_DIGITS[4], SEG_BLANK },    // 3/4
    { SEG_DIGITS[1], SEG_SLASH, SEG_DIGITS[2], SEG_BLANK },    // 1/2
    { SEG_DIGITS[1], SEG_SLASH, SEG_DIGITS[4], SEG_BLANK },    // 1/4
    { SEG_DIGITS[1], SEG_SLASH, SEG_DIGITS[1], SEG_DIGITS[6] }  // 1/16
};

// Segments for Gate note divisions: 1/4, 1/2, 3/4
static const uint8_t SEG_GATE_DIVS[3][4] = {
    { SEG_DIGITS[1], SEG_SLASH, SEG_DIGITS[4], SEG_BLANK },    // 1/4
    { SEG_DIGITS[1], SEG_SLASH, SEG_DIGITS[2], SEG_BLANK },    // 1/2
    { SEG_DIGITS[3], SEG_SLASH, SEG_DIGITS[4], SEG_BLANK }     // 3/4
};

// State
static bool     g_showing_div = false;
static uint32_t g_div_show_ms = 0;
static uint16_t g_current_bpm = 120;

// ---------------------------------------------------------------------------
// TM1637 bit-bang protocol
// ---------------------------------------------------------------------------
static void tm_delay() {
    delayMicroseconds(5);
}

static void tm_start() {
    pinMode(TM_DIO, OUTPUT);
    digitalWrite(TM_DIO, HIGH);
    digitalWrite(TM_CLK, HIGH);
    tm_delay();
    digitalWrite(TM_DIO, LOW);
    tm_delay();
    digitalWrite(TM_CLK, LOW);
    tm_delay();
}

static void tm_stop() {
    pinMode(TM_DIO, OUTPUT);
    digitalWrite(TM_DIO, LOW);
    tm_delay();
    digitalWrite(TM_CLK, HIGH);
    tm_delay();
    digitalWrite(TM_DIO, HIGH);
    tm_delay();
}

static void tm_writeByte(uint8_t b) {
    for (uint8_t i = 0; i < 8; i++) {
        digitalWrite(TM_CLK, LOW);
        tm_delay();
        digitalWrite(TM_DIO, (b & 0x01) ? HIGH : LOW);
        b >>= 1;
        tm_delay();
        digitalWrite(TM_CLK, HIGH);
        tm_delay();
    }
    // ACK: release DIO, clock one more pulse, ignore ACK level
    digitalWrite(TM_CLK, LOW);
    pinMode(TM_DIO, INPUT);
    tm_delay();
    digitalWrite(TM_CLK, HIGH);
    tm_delay();
    digitalWrite(TM_CLK, LOW);
    pinMode(TM_DIO, OUTPUT);
}

static void tm_writeSegments(const uint8_t segs[4]) {
    // 1. Data command: auto-increment mode
    tm_start();
    tm_writeByte(0x40);
    tm_stop();

    // 2. Address command + 4 segment bytes
    tm_start();
    tm_writeByte(0xC0);  // start at address 0 (leftmost digit)
    for (uint8_t i = 0; i < 4; i++) {
        tm_writeByte(segs[i]);
    }
    tm_stop();

    // 3. Display control: ON, maximum brightness
    tm_start();
    tm_writeByte(0x8F);
    tm_stop();
}

// ---------------------------------------------------------------------------
// BPM formatting: right-align, no leading zeros, blanks on left
//   e.g. 120 → [' ', '1', '2', '0']
//        60  → [' ', ' ', '6', '0']
// ---------------------------------------------------------------------------
static void tm_showBpm(uint16_t bpm) {
    uint8_t segs[4];

    segs[3] = SEG_DIGITS[bpm % 10];
    bpm /= 10;
    segs[2] = (bpm > 0) ? SEG_DIGITS[bpm % 10] : SEG_BLANK;
    bpm /= 10;
    segs[1] = (bpm > 0) ? SEG_DIGITS[bpm % 10] : SEG_BLANK;
    segs[0] = SEG_BLANK;   // hundreds never > 2 for 60–200 BPM, never fill left digit

    tm_writeSegments(segs);
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void displayInit() {
    pinMode(TM_DIO, OUTPUT);
    pinMode(TM_CLK, OUTPUT);
    digitalWrite(TM_DIO, HIGH);
    digitalWrite(TM_CLK, HIGH);

    // Clear display
    uint8_t blank[4] = { SEG_BLANK, SEG_BLANK, SEG_BLANK, SEG_BLANK };
    tm_writeSegments(blank);
}

void displayBpm(uint16_t bpm) {
    g_current_bpm = bpm;
    g_showing_div = false;
    tm_showBpm(bpm);
}

void displayDelayDivision(uint8_t div_idx) {
    if (div_idx > 4) div_idx = 4;
    tm_writeSegments(SEG_DELAY_DIVS[div_idx]);
    g_showing_div = true;
    g_div_show_ms = millis();
}

void displayGateDivision(uint8_t div_idx) {
    if (div_idx > 2) div_idx = 2;
    tm_writeSegments(SEG_GATE_DIVS[div_idx]);
    g_showing_div = true;
    g_div_show_ms = millis();
}

void displayTick() {
    if (g_showing_div && (millis() - g_div_show_ms) >= DISPLAY_DIV_TIMEOUT_MS) {
        displayBpm(g_current_bpm);
    }
}
