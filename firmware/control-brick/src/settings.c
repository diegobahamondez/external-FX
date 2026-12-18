// Control brick: settings in the last flash sector (as the DSP brick's src/settings.c).
//
// Erasing flash stops XIP. Core 0 does it with its interrupts off (the 2 kHz sampler pauses for about 50 ms);
// core 1 keeps running the master effect because everything on its path is in RAM (tools/check_ram.py checks
// the call graph of the audio interrupt in the built ELF).

#include "settings.h"

#include <stddef.h>
#include <string.h>

#include "bpm_detect.h"
#include "hardware/flash.h"
#include "hardware/sync.h"

#define SETTINGS_MAGIC 0x43584643u  // "CFXC"
#define SETTINGS_VERSION 1
#define SETTINGS_OFFSET (PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE)
#define SAVE_DELAY_MS 3000

typedef struct {
    uint32_t magic;
    uint32_t version;
    settings_t s;
    uint32_t crc;
} stored_t;

_Static_assert(sizeof(stored_t) <= FLASH_PAGE_SIZE, "settings must fit one flash page");

static settings_t pending;
static bool dirty;
static uint32_t dirty_since_ms;
static uint32_t last_poll_ms;

static uint32_t crc32(const uint8_t *p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int k = 0; k < 8; k++) {
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
        }
    }
    return ~c;
}

void settings_defaults(settings_t *s) {
    memset(s, 0, sizeof(*s));
    s->master_type = 1;  // ECHO, not engaged until the encoder is clicked
    static const master_fx_settings_t defaults[MASTER_FX_COUNT] = {
        {0, 11, {60, 55, 45, 50}},  // echo: 1/4 dotted, tone, feedback 45 %
        {0, 9, {70, 35, 60, 60}},   // filter: 1/4 -> 2-bar sweep
        {0, 6, {80, 100, 0, 50}},   // repeat: 1/8 slices, no decay
        {1, 6, {55, 50, 60, 30}},   // reverb: hall, 1/8 pre-delay
    };
    memcpy(s->fx, defaults, sizeof(defaults));
    s->auto_on = 1;
    s->sync_on = 1;
    s->bpm_range = BPM_RANGE_DEFAULT;
    s->pt_division[0] = 9;  // 1/4
    s->pt_division[1] = 6;  // 1/8
    s->brightness = 100;
}

static void sanitise(settings_t *s) {
    if (s->master_type > MASTER_FX_COUNT) {
        s->master_type = 0;
    }
    for (int i = 0; i < MASTER_FX_COUNT; i++) {
        if (s->fx[i].division > 12) {
            s->fx[i].division = 9;
        }
        for (int k = 0; k < MASTER_KNOBS; k++) {
            if (s->fx[i].knob[k] > 100) {
                s->fx[i].knob[k] = 50;
            }
        }
    }
    if (s->bpm_range >= BPM_RANGE_COUNT) {
        s->bpm_range = BPM_RANGE_DEFAULT;
    }
    for (int i = 0; i < 2; i++) {
        if (s->pt_division[i] < 1 || s->pt_division[i] > 12) {
            s->pt_division[i] = 9;
        }
    }
    if (s->brightness < 10 || s->brightness > 100) {
        s->brightness = 100;
    }
}

void settings_load(settings_t *s) {
    const stored_t *st = (const stored_t *)(XIP_BASE + SETTINGS_OFFSET);
    if (st->magic == SETTINGS_MAGIC && st->version == SETTINGS_VERSION
        && st->crc == crc32((const uint8_t *)&st->s, sizeof(st->s))) {
        *s = st->s;
        sanitise(s);
    } else {
        settings_defaults(s);
    }
    pending = *s;
}

void settings_changed(const settings_t *s) {
    if (memcmp(s, &pending, sizeof(pending)) == 0 && !dirty) {
        return;
    }
    pending = *s;
    dirty = true;
    dirty_since_ms = last_poll_ms;
}

static void save_now(void) {
    const stored_t *current = (const stored_t *)(XIP_BASE + SETTINGS_OFFSET);
    if (current->magic == SETTINGS_MAGIC && current->version == SETTINGS_VERSION
        && memcmp(&current->s, &pending, sizeof(pending)) == 0) {
        return;
    }
    static uint8_t page[FLASH_PAGE_SIZE];
    memset(page, 0xFF, sizeof(page));
    stored_t st;
    st.magic = SETTINGS_MAGIC;
    st.version = SETTINGS_VERSION;
    st.s = pending;
    st.crc = crc32((const uint8_t *)&st.s, sizeof(st.s));
    memcpy(page, &st, sizeof(st));

    uint32_t irq = save_and_disable_interrupts();
    flash_range_erase(SETTINGS_OFFSET, FLASH_SECTOR_SIZE);
    flash_range_program(SETTINGS_OFFSET, page, FLASH_PAGE_SIZE);
    restore_interrupts(irq);
}

void settings_poll(uint32_t now_ms) {
    last_poll_ms = now_ms;
    if (dirty && now_ms - dirty_since_ms >= SAVE_DELAY_MS) {
        dirty = false;
        save_now();
    }
}
