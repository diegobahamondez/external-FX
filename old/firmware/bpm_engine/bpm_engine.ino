// =============================================================================
//  bpm_engine.ino  —  BPM Engine main sketch
//  Target: ATmega328P-PU @ 16 MHz (Arduino Uno/Pro Mini bootloader)
//
//  Hardware:
//    - TM1637 4-digit display  (D2=DIO, D8=CLK)
//    - BPM setting potentiometer (A0, analog input)
//    - Delay division button   (D6, INPUT_PULLUP, active-low)
//    - Gate  division button   (D7, INPUT_PULLUP, active-low)
//    - Delay PWM output         (D3, Timer2 OC2B, 31.25 kHz)
//    - Gate PWM output         (D9, Timer1 OC1A, 31.25 kHz)
//    - BPM beat LED            (D12, active-high)
// =============================================================================

#include "delay_control.h"
#include "gate_control.h"
#include "bpm_detect.h"
#include "display.h"

// ---------------------------------------------------------------------------
// Pin definitions
// ---------------------------------------------------------------------------
#define PIN_BPM_POT    A0
#define PIN_BTN_DELAY  6
#define PIN_BTN_GATE   7
#define PIN_BEAT_LED   12

// ---------------------------------------------------------------------------
// Globals
// ---------------------------------------------------------------------------
uint16_t g_bpm = 120;   // current BPM (60–200)

// Division states:
// Delay divisions: 0=1/1 (1 full beat), 1=3/4, 2=1/2, 3=1/4, 4=1/16
uint8_t g_div_delay = 3; // Default to 1/4 division

// Gate divisions: 0=1/4 (1 beat), 1=1/2, 2=3/4
uint8_t g_div_gate  = 0;

// Delay division multipliers (numerator / 16 of a beat)
// delay_ms = (60000 / BPM) * (DIV_DELAY_NUM[div] / 16.0)
static const uint8_t DIV_DELAY_NUM[5] = { 16, 12, 8, 4, 1 };

// Gate division multipliers (numerator / 4 of a beat)
// gate_ms = (60000 / BPM) * (DIV_GATE_NUM[div] / 4.0)
static const uint8_t DIV_GATE_NUM[3]  = { 4,  2, 3 };

// ---------------------------------------------------------------------------
// Helpers: compute periods from BPM + division indexes
// Done in integer arithmetic to avoid float overhead.
// ---------------------------------------------------------------------------
static uint16_t delayDivToMs(uint16_t bpm, uint8_t div_idx) {
    return (uint16_t)(((uint32_t)60000 * DIV_DELAY_NUM[div_idx]) / ((uint32_t)bpm * 16));
}

static uint16_t gateDivToMs(uint16_t bpm, uint8_t div_idx) {
    return (uint16_t)(((uint32_t)60000 * DIV_GATE_NUM[div_idx]) / ((uint32_t)bpm * 4));
}

// ---------------------------------------------------------------------------
// Update output channels whenever BPM or a division changes
// ---------------------------------------------------------------------------
static void updateOutputs() {
    uint16_t ms_delay = delayDivToMs(g_bpm, g_div_delay);
    uint16_t ms_gate  = gateDivToMs(g_bpm, g_div_gate);

    setDelayTime(CHANNEL_DELAY, ms_delay);
    setGatePeriod(ms_gate);
}

// ---------------------------------------------------------------------------
// setup()
// ---------------------------------------------------------------------------
void setup() {
    // Inputs (potentiometer and active-low buttons)
    pinMode(PIN_BPM_POT,   INPUT);
    pinMode(PIN_BTN_DELAY, INPUT_PULLUP);
    pinMode(PIN_BTN_GATE,  INPUT_PULLUP);

    // Beat LED
    pinMode(PIN_BEAT_LED, OUTPUT);
    digitalWrite(PIN_BEAT_LED, LOW);

    // Sub-module init
    delayControlInit();   // configure Timer 2 for PWM
    gateControlInit();    // configure Timer1 for gate PWM
    bpmDetectInit();      // reset button debounce states
    displayInit();        // TM1637 init

    // Apply initial BPM from potentiometer
    int raw_pot = analogRead(PIN_BPM_POT);
    g_bpm = map(raw_pot, 0, 1023, 60, 200);

    updateOutputs();
    displayBpm(g_bpm);
}

// ---------------------------------------------------------------------------
// loop()
// ---------------------------------------------------------------------------
void loop() {
    bool changed = false;

    // ---- Read BPM Potentiometer ------------------------------------------
    static float filtered_pot = -1;
    int raw_pot = analogRead(PIN_BPM_POT);
    
    if (filtered_pot < 0) {
        filtered_pot = raw_pot;
    } else {
        filtered_pot = 0.9 * filtered_pot + 0.1 * raw_pot;
    }
    
    // Map with a rounding offset of 0.5 to prevent biasing down
    uint16_t pot_bpm = map((int)(filtered_pot + 0.5), 0, 1023, 60, 200);
    
    if (pot_bpm != g_bpm) {
        g_bpm = pot_bpm;
        displayBpm(g_bpm);
        changed = true;
    }

    // ---- Division buttons -------------------------------------------------
    if (buttonCycled(PIN_BTN_DELAY)) {
        g_div_delay = (g_div_delay + 1) % 5;
        displayDelayDivision(g_div_delay);
        changed = true;
    }
    if (buttonCycled(PIN_BTN_GATE)) {
        g_div_gate = (g_div_gate + 1) % 3;
        displayGateDivision(g_div_gate);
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
