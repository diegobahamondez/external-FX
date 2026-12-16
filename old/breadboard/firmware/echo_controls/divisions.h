// =============================================================================
//  divisions.h  -  note divisions, shortest first. DIV + = next longer.
// =============================================================================
#pragma once
#include <Arduino.h>

struct Division {
    const char *name;      // for Serial
    char seg[4];           // for the 7-segment display, '.' lights the point of the previous digit
    uint8_t num;           // length = num / den quarter notes
    uint8_t den;
};

static const Division DIVISIONS[] = {
    {"1/16", "16 ", 1, 4},
    {"1/8T", "8t ", 1, 3},
    {"1/8",  "8  ", 1, 2},
    {"1/4T", "4t ", 2, 3},
    {"1/8.", "8. ", 3, 4},
    {"1/4",  "4  ", 1, 1},
    {"1/4.", "4. ", 3, 2},
    {"1/2",  "2  ", 2, 1},
};
static const uint8_t DIVISION_COUNT = sizeof(DIVISIONS) / sizeof(DIVISIONS[0]);
static const uint8_t DIVISION_DEFAULT_ECHO  = 4;   // 1/8.
static const uint8_t DIVISION_DEFAULT_DELAY = 5;   // 1/4

inline float divisionMs(float bpm, uint8_t index) {
    return 60000.0 / bpm * DIVISIONS[index].num / DIVISIONS[index].den;
}
