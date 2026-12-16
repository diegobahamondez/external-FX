// =============================================================================
//  tap_tempo.h  -  TAP button on D2: edge time from the interrupt, debounce by re-arm
// =============================================================================
#pragma once
#include <Arduino.h>

enum TapEvent : uint8_t {
    TAP_NONE = 0,
    TAP_FIRST,      // first tap of a sequence: phase reset only
    TAP_TEMPO       // a new tempo is available
};

void     tapBegin();
TapEvent tapService(float &bpm);     // call every loop
uint32_t tapLastMicros();            // time of the last accepted tap (beat phase)
