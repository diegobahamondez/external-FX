// DSP brick: settings kept in the last 4 kB sector of the 16 MB flash (the effect choice survives power-off).

#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

#define SETTINGS_MAX_EFFECTS 16

typedef struct {
    uint8_t effect;                          // 0-based index into fx_table
    uint8_t variant[SETTINGS_MAX_EFFECTS];   // per effect: plate / hall, stereo / ping-pong, ...
    uint8_t division[SETTINGS_MAX_EFFECTS];  // per effect: DIV- / DIV+ division (0 = FREE)
} settings_t;

// loads the saved settings, or defaults (effect 1, variant 0, FREE) when the sector is blank or corrupt
void settings_load(settings_t *s);

// call after any change: the sector is written 3 s after the last change (flash wear, and erasing pauses core 0
// for about 50 ms). Core 1 keeps processing audio meanwhile: it runs from RAM.
void settings_changed(const settings_t *s);
void settings_poll_1ms(void);

#endif
