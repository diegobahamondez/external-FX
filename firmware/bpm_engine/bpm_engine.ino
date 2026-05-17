// =============================================================================
//  bpm_engine.ino  —  BPM Engine main sketch
//  Target: ATmega328P-PU @ 16 MHz (Arduino Uno/Pro Mini bootloader)
//
//  Hardware:
//    - TM1637 4-digit display  (D2=DIO, D3=CLK)
//    - Tap tempo button        (D4, INPUT_PULLUP, active-low)
//    - Echo  division button   (D5, INPUT_PULLUP, active-low)
//    - Delay division button   (D6, INPUT_PULLUP, active-low)
//    - Gate  division button   (D7, INPUT_PULLUP, active-low)
//    - MCP4131 #1 Echo digipot (SPI: MOSI=D11, SCK=D13, CS=D10)
//    - MCP4131 #2 Delay digipot(SPI: MOSI=D11, SCK=D13, CS=A1)
//    - Gate PWM output         (D9, Timer1 OC1A, 31.25 kHz)
//    - BPM beat LED            (D12, active-high)
// =============================================================================

#include <SPI.h>
#include "delay_control.h"
#include "gate_control.h"
#include "bpm_detect.h"
#include "display.h"

// ---------------------------------------------------------------------------
// Pin definitions
// ---------------------------------------------------------------------------
#define PIN_BTN_TAP    4
#define PIN_BTN_ECHO   5
#define PIN_BTN_DELAY  6
#define PIN_BTN_GATE   7
#define PIN_BEAT_LED   12

// ---------------------------------------------------------------------------
// Globals
// ---------------------------------------------------------------------------
uint16_t g_bpm = 120;   // current BPM (60–200)

// Division states per effect: 0=1/4, 1=1/2, 2=3/4
uint8_t g_div_echo  = 0;
uint8_t g_div_delay = 0;
uint8_t g_div_gate  = 0;

// Division multipliers (numerator / 4 of a beat, in units of quarter-note fractions)
// delay_ms = beat_ms * numerator / 4
static const uint8_t DIV_NUM[3]   = { 4, 2, 3 };   // 1/4 → ×1, 1/2 → ×0.5, 3/4 → ×0.75
static const uint8_t DIV_DEN[3]   = { 4, 4, 4 };   // denominator always 4

// ---------------------------------------------------------------------------
// Helper: compute delay_ms from BPM + division index
//   delay_ms = (60000 / BPM) * (DIV_NUM[div] / 4.0)
//   = (60000 * DIV_NUM[div]) / (BPM * 4)
// Done entirely in integer arithmetic to avoid float.
// ---------------------------------------------------------------------------
static uint16_t divToMs(uint16_t bpm, uint8_t div_idx) {
    return (uint16_t)(((uint32_t)60000 * DIV_NUM[div_idx]) / ((uint32_t)bpm * 4));
}

// ---------------------------------------------------------------------------
// Update all three output channels whenever BPM or a division changes
// ---------------------------------------------------------------------------
static void updateOutputs() {
    uint16_t ms_echo  = divToMs(g_bpm, g_div_echo);
    uint16_t ms_delay = divToMs(g_bpm, g_div_delay);
    uint16_t ms_gate  = divToMs(g_bpm, g_div_gate);

    setDelayTime(CHANNEL_ECHO,  ms_echo);
    setDelayTime(CHANNEL_DELAY, ms_delay);
    setGatePeriod(ms_gate);
}

// ---------------------------------------------------------------------------
// setup()
// ---------------------------------------------------------------------------
void setup() {
    // Button inputs (active-low via internal pull-up)
    pinMode(PIN_BTN_TAP,   INPUT_PULLUP);
    pinMode(PIN_BTN_ECHO,  INPUT_PULLUP);
    pinMode(PIN_BTN_DELAY, INPUT_PULLUP);
    pinMode(PIN_BTN_GATE,  INPUT_PULLUP);

    // Beat LED
    pinMode(PIN_BEAT_LED, OUTPUT);
    digitalWrite(PIN_BEAT_LED, LOW);

    // Sub-module init
    SPI.begin();
    delayControlInit();   // set both MCP4131s to default (120 BPM, 1/4 division)
    gateControlInit();    // configure Timer1 for gate PWM
    bpmDetectInit();      // reset tap-tempo state
    displayInit();        // TM1637 init

    // Apply initial values
    updateOutputs();
    displayBpm(g_bpm);
}

// ---------------------------------------------------------------------------
// loop()
// ---------------------------------------------------------------------------
void loop() {
    bool changed = false;

    // ---- Tap tempo --------------------------------------------------------
    if (bpmDetectUpdate(PIN_BTN_TAP)) {
        g_bpm = bpmDetectGet();
        displayBpm(g_bpm);
        changed = true;
    }

    // ---- Division buttons -------------------------------------------------
    if (buttonCycled(PIN_BTN_ECHO)) {
        g_div_echo = (g_div_echo + 1) % 3;
        displayDivision(g_div_echo);
        changed = true;
    }
    if (buttonCycled(PIN_BTN_DELAY)) {
        g_div_delay = (g_div_delay + 1) % 3;
        displayDivision(g_div_delay);
        changed = true;
    }
    if (buttonCycled(PIN_BTN_GATE)) {
        g_div_gate = (g_div_gate + 1) % 3;
        displayDivision(g_div_gate);
        changed = true;
    }

    // ---- Update analog outputs if anything changed ------------------------
    if (changed) {
        updateOutputs();
    }

    // ---- Beat LED flash (non-blocking) ------------------------------------
    gateControlTick();        // advances gate timer, flashes LED via callback
    displayTick();            // returns display to BPM after brief division show
}
