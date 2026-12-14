// =============================================================================
//  gate_control.cpp  —  V2164D gate/chop rhythm generator
//
//  How this works:
//    Timer1 is configured for Phase-Correct PWM at ~31.25 kHz (TOP = ICR1 = 256).
//    At 16 MHz with prescaler=1: f_pwm = 16000000 / (2 × 256) = 31250 Hz.
//    The 31.25 kHz carrier is filtered by a 2-pole RC (cutoff ~160 Hz) before
//    reaching the V2164D CV input — the PT2399 sees only a stable DC voltage.
//
//    The *duty cycle* of the PWM encodes the CV voltage:
//      OCR1A = 0   → 0 V smoothed  → V2164D gain = unity (gate OPEN)
//      OCR1A = 170 → ~3.3 V        → V2164D gain ≈ −100 dB (gate CLOSED)
//
//    The gate RHYTHM is implemented in software by a simple millis()-based
//    state machine that alternates between OPEN and CLOSED states:
//
//      |← period_ms ────────────────────────────────────────────|
//      |← closed_ms →|← open_ms →|← closed_ms →|← open_ms →|
//
//    closed_ms = period_ms × duty_pct / 100
//    open_ms   = period_ms − closed_ms
//
//  Pin: D9 (OC1A = Timer1 channel A)
//  Beat LED: D12, flashes on gate-open transitions.
// =============================================================================

#include "gate_control.h"
#include <Arduino.h>

#define PIN_GATE_PWM   9
#define PIN_BEAT_LED   12

// OCR1A values for gate OPEN (0 V) and CLOSED (~3.3 V)
#define OCR_GATE_OPEN    0     // 0% duty → 0 V
#define OCR_GATE_CLOSED  170  // 170/256 ≈ 66% duty → ~3.3 V

// Default: 120 BPM 1/4 = 500 ms period, 50% closed
static uint16_t g_period_ms = 500;
static uint8_t  g_duty_pct  = 50;

// State machine
typedef enum { GATE_OPEN, GATE_CLOSED } GateState_t;
static GateState_t g_state = GATE_OPEN;
static uint32_t    g_state_start_ms = 0;

// ---------------------------------------------------------------------------
// Timer1 setup: Phase-Correct PWM, TOP=ICR1=255, prescaler=1
//   f_pwm = 16 MHz / (2 × 256) = 31.25 kHz
// ---------------------------------------------------------------------------
static void timer1Init() {
    // Disable Timer1 interrupts
    TIMSK1 = 0;

    // Phase-Correct PWM, TOP=ICR1, OC1A non-inverting
    // WGM13:10 = 1010 (Phase-Correct, TOP=ICR1)
    // COM1A1:0 = 10 (clear OC1A on match, set at BOTTOM)
    TCCR1A = _BV(COM1A1) | _BV(WGM11);
    TCCR1B = _BV(WGM13) | _BV(CS10);   // prescaler=1

    ICR1  = 255;    // TOP → f_pwm ≈ 31.25 kHz
    OCR1A = OCR_GATE_OPEN;

    pinMode(PIN_GATE_PWM, OUTPUT);
}

// ---------------------------------------------------------------------------
// State machine helpers
// ---------------------------------------------------------------------------
static void enterOpen() {
    OCR1A = OCR_GATE_OPEN;
    g_state = GATE_OPEN;
    g_state_start_ms = millis();

    // Beat LED: flash for 30 ms on gate-open (start of beat)
    digitalWrite(PIN_BEAT_LED, HIGH);
}

static void enterClosed() {
    OCR1A = OCR_GATE_CLOSED;
    g_state = GATE_CLOSED;
    g_state_start_ms = millis();
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void gateControlInit() {
    pinMode(PIN_BEAT_LED, OUTPUT);
    digitalWrite(PIN_BEAT_LED, LOW);
    timer1Init();
    g_state_start_ms = millis();
    enterOpen();
}

void setGatePeriod(uint16_t period_ms) {
    if (period_ms < 100) period_ms = 100;   // 600 BPM max
    if (period_ms > 2000) period_ms = 2000; // 30 BPM min
    g_period_ms = period_ms;
}

void setGateDuty(uint8_t duty_pct) {
    if (duty_pct > 100) duty_pct = 100;
    g_duty_pct = duty_pct;
}

void gateControlTick() {
    uint32_t now     = millis();
    uint32_t elapsed = now - g_state_start_ms;

    uint16_t closed_ms = (uint16_t)(((uint32_t)g_period_ms * g_duty_pct) / 100);
    uint16_t open_ms   = g_period_ms - closed_ms;

    // Beat LED auto-off after 30 ms
    if (g_state == GATE_OPEN && elapsed >= 30) {
        digitalWrite(PIN_BEAT_LED, LOW);
    }

    if (g_state == GATE_OPEN && elapsed >= open_ms) {
        enterClosed();
    } else if (g_state == GATE_CLOSED && elapsed >= closed_ms) {
        enterOpen();
    }
}
