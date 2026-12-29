// Control brick: settings kept through power-off (last two flash sectors, one record per page, saved 3 s after
// the last change, and at once when PWR_OK falls).
//
// The tempo is saved only when the user sets it (TAP, encoder): AUTO changes it all the time and would wear the
// flash. At power-up the saved tempo runs as HOLD until the detector locks (or as MANUAL with AUTO off).

#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

#define MASTER_FX_COUNT 4  // ECHO, FILTER, REPEAT, REVERB (fx/master_table.c)
#define MASTER_KNOBS 4     // 0 LEVEL, 1-3 per effect

typedef struct {
    uint8_t variant;
    uint8_t division;            // index into fx_divisions (ICD-3), 0 = FREE
    uint8_t knob[MASTER_KNOBS];  // percent 0-100
} master_fx_settings_t;

typedef struct {
    uint8_t master_type;  // 0 = OFF, 1..MASTER_FX_COUNT = fx_table[type - 1]
    master_fx_settings_t fx[MASTER_FX_COUNT];
    uint16_t bpm_x10;     // last tempo set by the user, 0 = none
    uint8_t auto_on;
    uint8_t sync_on;
    uint8_t bpm_range;    // index into bpm_ranges
    uint8_t pt_division[2];  // echo (0x62), delay (0x63): division index 1..12
    uint8_t brightness;   // backlight percent 10-100
    uint8_t rotate180;
    uint8_t reserved[7];
} settings_t;

void settings_defaults(settings_t *s);
void settings_load(settings_t *s);         // defaults if the sector is blank or from another version
void settings_changed(const settings_t *s);
// defer: postpone the save (the beat repeat is using the PSRAM, which a flash write takes off the bus; or the
// 12 V is failing, when only the power-fail save may write)
void settings_poll(uint32_t now_ms, bool defer);

// save a pending change now (before a reset the firmware starts itself)
void settings_save_now(void);

// PWR_OK falling, from its interrupt: a pending change goes into the erased page that is kept ready (one page
// program, no erase). False if it could not be written.
bool settings_power_fail_save(void);

bool settings_dirty(void);
uint32_t settings_save_count(void);  // records written since power-up

#endif
