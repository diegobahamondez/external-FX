// DSP brick: settings in flash.
//
// Erasing / programming flash stops XIP (execute in place). Core 0 does it with its interrupts off. Core 1 is
// NOT paused: it must not touch flash meanwhile, which holds because everything on its path is in RAM (the
// audio interrupt, fx_engine_process, the effects' apply / process, the sine table; see DSP_RAMFUNC in
// dsp/dsp_core.h and -fno-tree-loop-distribute-patterns in CMakeLists.txt). This keeps the wet running while a
// setting is saved. To verify on a board: change the division repeatedly with audio running and listen for a
// dropout 3 s later. If one appears, something on core 1 is in flash; the fallback is flash_safe_execute()
// with multicore lockout (wet drops out for about 50 ms per save).

#include "settings.h"

#include <stddef.h>
#include <string.h>

#include "hardware/flash.h"
#include "hardware/sync.h"
#include "pico/time.h"

#define SETTINGS_MAGIC 0x53445846u  // "FXDS"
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

void settings_load(settings_t *s) {
    const stored_t *st = (const stored_t *)(XIP_BASE + SETTINGS_OFFSET);
    if (st->magic == SETTINGS_MAGIC && st->version == SETTINGS_VERSION
        && st->crc == crc32((const uint8_t *)&st->s, sizeof(st->s))) {
        *s = st->s;
    } else {
        memset(s, 0, sizeof(*s));
    }
    pending = *s;
}

void settings_changed(const settings_t *s) {
    pending = *s;
    dirty = true;
    dirty_since_ms = to_ms_since_boot(get_absolute_time());
}

static void save_now(void) {
    const stored_t *current = (const stored_t *)(XIP_BASE + SETTINGS_OFFSET);
    if (current->magic == SETTINGS_MAGIC && memcmp(&current->s, &pending, sizeof(pending)) == 0) {
        return;  // already there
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

void settings_poll_1ms(void) {
    if (dirty && to_ms_since_boot(get_absolute_time()) - dirty_since_ms >= SAVE_DELAY_MS) {
        dirty = false;
        save_now();
    }
}
