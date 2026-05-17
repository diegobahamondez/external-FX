// =============================================================================
//  bpm_detect.cpp  —  Tap tempo BPM detection
//
//  Algorithm:
//    - User taps a button repeatedly.
//    - On each press, record millis() timestamp.
//    - After 4+ taps, compute average interval of the last 4 gaps:
//        interval_ms = (t[n] − t[n−4]) / 4
//    - BPM = 60000 / interval_ms
//    - Clamp result to 60–200 BPM.
//    - A tap gap > 2000 ms (30 BPM) resets the sequence.
//
//  Debounce: a tap is only counted once per press (falling edge, active-low),
//  with a 50 ms debounce window.
// =============================================================================

#include "bpm_detect.h"
#include <Arduino.h>

// ---------------------------------------------------------------------------
// Tap tempo state
// ---------------------------------------------------------------------------
#define TAP_HISTORY_SIZE  5   // store 5 timestamps to get 4 intervals
#define TAP_TIMEOUT_MS    2000
#define TAP_DEBOUNCE_MS   50
#define BPM_MIN           60
#define BPM_MAX           200

static uint32_t g_tap_times[TAP_HISTORY_SIZE];
static uint8_t  g_tap_count   = 0;
static uint32_t g_last_tap_ms = 0;
static bool     g_tap_pending = false;   // waiting for button release
static uint32_t g_debounce_ms = 0;
static uint16_t g_bpm         = 120;

// ---------------------------------------------------------------------------
// Division button debounce state (supports up to 4 buttons, keyed by pin)
// ---------------------------------------------------------------------------
#define MAX_BUTTONS 4
static struct {
    uint8_t  pin;
    bool     last_state;    // LOW = pressed
    uint32_t last_change;
} g_buttons[MAX_BUTTONS];
static uint8_t g_button_count = 0;

static int findOrRegisterButton(uint8_t pin) {
    for (int i = 0; i < g_button_count; i++) {
        if (g_buttons[i].pin == pin) return i;
    }
    if (g_button_count < MAX_BUTTONS) {
        int idx = g_button_count++;
        g_buttons[idx].pin        = pin;
        g_buttons[idx].last_state = HIGH;  // unpressed
        g_buttons[idx].last_change = 0;
        return idx;
    }
    return -1;
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void bpmDetectInit() {
    g_tap_count   = 0;
    g_tap_pending = false;
    g_bpm         = 120;
    g_button_count = 0;
}

bool bpmDetectUpdate(uint8_t pin) {
    uint32_t now  = millis();
    bool     btn  = (digitalRead(pin) == LOW);   // true = pressed

    // Debounce: only register a new tap on the falling edge (HIGH→LOW),
    // ignore bounces for TAP_DEBOUNCE_MS after.
    if (btn && !g_tap_pending && (now - g_debounce_ms) > TAP_DEBOUNCE_MS) {
        g_tap_pending  = true;
        g_debounce_ms  = now;

        // Reset if too long since last tap
        if (g_tap_count > 0 && (now - g_last_tap_ms) > TAP_TIMEOUT_MS) {
            g_tap_count = 0;
        }

        // Store tap timestamp
        if (g_tap_count < TAP_HISTORY_SIZE) {
            g_tap_times[g_tap_count] = now;
            g_tap_count++;
        } else {
            // Shift buffer: drop oldest, append new
            for (uint8_t i = 0; i < TAP_HISTORY_SIZE - 1; i++) {
                g_tap_times[i] = g_tap_times[i + 1];
            }
            g_tap_times[TAP_HISTORY_SIZE - 1] = now;
        }
        g_last_tap_ms = now;

        // Compute BPM once we have at least 2 taps (1 interval)
        if (g_tap_count >= 2) {
            uint8_t  n_taps     = g_tap_count;
            uint8_t  n_intervals = n_taps - 1;
            uint32_t total_span = g_tap_times[n_taps - 1] - g_tap_times[0];
            uint32_t avg_ms     = total_span / n_intervals;

            if (avg_ms > 0) {
                uint16_t bpm = (uint16_t)(60000UL / avg_ms);
                if (bpm < BPM_MIN) bpm = BPM_MIN;
                if (bpm > BPM_MAX) bpm = BPM_MAX;
                g_bpm = bpm;
                return true;
            }
        }
    }

    // Clear pending flag when button is released
    if (!btn) {
        g_tap_pending = false;
    }

    return false;
}

uint16_t bpmDetectGet() {
    return g_bpm;
}

bool buttonCycled(uint8_t pin) {
    int idx = findOrRegisterButton(pin);
    if (idx < 0) return false;

    uint32_t now  = millis();
    bool     state = (digitalRead(pin) == LOW);

    // Detect falling edge (HIGH→LOW = press) with 50 ms debounce
    if (state && !g_buttons[idx].last_state &&
        (now - g_buttons[idx].last_change) > 50) {
        g_buttons[idx].last_state  = state;
        g_buttons[idx].last_change = now;
        return true;   // one-shot trigger
    }

    if (!state && g_buttons[idx].last_state) {
        g_buttons[idx].last_state  = state;
        g_buttons[idx].last_change = now;
    }

    return false;
}
