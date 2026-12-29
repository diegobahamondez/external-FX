// Control brick: settings in the last two flash sectors, one record per 256-byte page.
//
// Each save programs the next erased page with a sequence number; loading takes the valid record with the
// highest one. A sector is erased only when no erased page is left, and then right after a normal save, so
// there is always an erased page waiting. That makes the power-fail save (PWR_OK falling, CTL-016) a single page
// program: 0.7 ms typical, 3 ms at most for the W25Q128JV, no erase. An interrupted write leaves a record with a
// bad CRC and the previous one still valid. 32 pages: each sector is erased once every 16 saves.
//
// Erasing or programming flash stops XIP. Core 0 does it with its interrupts off (a page program about 1 ms; an
// erase about 50 ms, once in 16 saves, when the 2 kHz sampler pauses; the BPM detector tolerates it). Core 1 keeps
// running the master effect because everything on its path is in RAM (tools/check_ram.py checks the call graph
// of the audio interrupt in the built ELF). The PSRAM shares the QSPI bus: core 1 is held off it for the write
// (bigmem_hold), a normal save waits while the beat repeat uses it, and the PSRAM's QMI configuration is put back
// afterwards (psram_restore).
//
// Firmware 0.1 / 0.2 kept one record (version 1) at the start of the last sector; it is read once if no newer
// record exists.

#include "settings.h"

#include <stddef.h>
#include <string.h>

#include "bigmem.h"
#include "bpm_detect.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "master_fx.h"
#include "psram.h"

#define SETTINGS_MAGIC 0x43584643u  // "CFXC"
#define SETTINGS_VERSION 2
#define SETTINGS_V1 1
#define SECTORS 2
#define PAGES_PER_SECTOR ((int)(FLASH_SECTOR_SIZE / FLASH_PAGE_SIZE))
#define SLOTS (SECTORS * PAGES_PER_SECTOR)
#define AREA_OFFSET (PICO_FLASH_SIZE_BYTES - SECTORS * FLASH_SECTOR_SIZE)
#define V1_OFFSET (PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE)
#define SAVE_DELAY_MS 3000

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t seq;
    settings_t s;
    uint32_t crc;  // over seq and s
} record_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    settings_t s;
    uint32_t crc;
} record_v1_t;

_Static_assert(sizeof(record_t) <= FLASH_PAGE_SIZE, "settings must fit one flash page");

static settings_t pending;
static volatile bool dirty;
static uint32_t dirty_since_ms;
static uint32_t last_poll_ms;
static int newest = -1;  // slot of the newest valid record
static uint32_t newest_seq;
static uint32_t save_count;
static uint8_t page[FLASH_PAGE_SIZE];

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

static uint32_t record_crc(const record_t *r) {
    return crc32((const uint8_t *)&r->seq, offsetof(record_t, crc) - offsetof(record_t, seq));
}

static const record_t *slot_ptr(int slot) {
    return (const record_t *)(XIP_BASE + AREA_OFFSET + (uint32_t)slot * FLASH_PAGE_SIZE);
}

static bool slot_valid(int slot) {
    const record_t *r = slot_ptr(slot);
    return r->magic == SETTINGS_MAGIC && r->version == SETTINGS_VERSION && r->crc == record_crc(r);
}

static bool slot_erased(int slot) {
    const uint32_t *w = (const uint32_t *)slot_ptr(slot);
    for (unsigned i = 0; i < FLASH_PAGE_SIZE / 4u; i++) {
        if (w[i] != 0xFFFFFFFFu) {
            return false;
        }
    }
    return true;
}

static int sector_of(int slot) {
    return slot / PAGES_PER_SECTOR;
}

// the first erased page after the newest record (around the ring), -1 if none
static int next_free(void) {
    for (int i = 1; i <= SLOTS; i++) {
        int s = (newest + i + SLOTS) % SLOTS;
        if (slot_erased(s)) {
            return s;
        }
    }
    return -1;
}

// ---------------------------------------------------------------- flash access (interrupts already off)
static void erase_sector(int sector) {
    bigmem_hold(true);
    flash_range_erase(AREA_OFFSET + (uint32_t)sector * FLASH_SECTOR_SIZE, FLASH_SECTOR_SIZE);
    psram_restore();
    bigmem_hold(false);
}

static void program_slot(int slot) {
    bigmem_hold(true);
    flash_range_program(AREA_OFFSET + (uint32_t)slot * FLASH_PAGE_SIZE, page, FLASH_PAGE_SIZE);
    psram_restore();
    bigmem_hold(false);
}

static void fill_page(void) {
    record_t r;
    memset(&r, 0, sizeof(r));
    r.magic = SETTINGS_MAGIC;
    r.version = SETTINGS_VERSION;
    r.seq = newest_seq + 1u;
    r.s = pending;
    r.crc = record_crc(&r);
    memset(page, 0xFF, sizeof(page));
    memcpy(page, &r, sizeof(r));
}

static bool write_record(int slot) {
    fill_page();
    program_slot(slot);
    if (!slot_valid(slot)) {
        return false;  // the page stays used; the previous record is still the newest
    }
    newest = slot;
    newest_seq = slot_ptr(slot)->seq;
    save_count++;
    return true;
}

// ---------------------------------------------------------------- settings
void settings_defaults(settings_t *s) {
    memset(s, 0, sizeof(*s));
    s->master_type = 1;  // ECHO, not engaged until FX ON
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
        if (s->fx[i].division >= master_fx_division_count((uint8_t)i)) {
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
    newest = -1;
    newest_seq = 0;
    for (int i = 0; i < SLOTS; i++) {
        if (slot_valid(i) && (newest < 0 || slot_ptr(i)->seq > newest_seq)) {
            newest = i;
            newest_seq = slot_ptr(i)->seq;
        }
    }
    const record_v1_t *v1 = (const record_v1_t *)(XIP_BASE + V1_OFFSET);
    if (newest >= 0) {
        *s = slot_ptr(newest)->s;
        sanitise(s);
    } else if (v1->magic == SETTINGS_MAGIC && v1->version == SETTINGS_V1
               && v1->crc == crc32((const uint8_t *)&v1->s, sizeof(v1->s))) {
        *s = v1->s;  // firmware 0.1 / 0.2: same settings_t
        sanitise(s);
    } else {
        settings_defaults(s);
    }
    pending = *s;
}

void settings_changed(const settings_t *s) {
    uint32_t irq = save_and_disable_interrupts();  // the power-fail save reads `pending` from an interrupt
    if (memcmp(s, &pending, sizeof(pending)) != 0 || dirty) {
        pending = *s;
        dirty_since_ms = last_poll_ms;  // 3 s after the last change
        dirty = true;
    }
    restore_interrupts(irq);
}

static bool same_as_newest(void) {
    return newest >= 0 && memcmp(&slot_ptr(newest)->s, &pending, sizeof(pending)) == 0;
}

static void save_now(void) {
    uint32_t irq = save_and_disable_interrupts();
    dirty = false;
    if (!same_as_newest()) {
        int slot = next_free();
        if (slot < 0) {
            // no erased page at all (first use, or unknown content): erase the sector without the newest record
            int sector = newest < 0 ? 0 : 1 - sector_of(newest);
            erase_sector(sector);
            slot = sector * PAGES_PER_SECTOR;
        }
        write_record(slot);
        if (next_free() < 0) {
            // keep an erased page for the power-fail save: erase the other sector now, while there is time
            erase_sector(1 - sector_of(newest < 0 ? slot : newest));
        }
    }
    restore_interrupts(irq);
}

void settings_poll(uint32_t now_ms, bool defer) {
    last_poll_ms = now_ms;
    if (dirty && !defer && now_ms - dirty_since_ms >= SAVE_DELAY_MS) {
        save_now();
    }
}

void settings_save_now(void) {
    if (dirty) {
        save_now();
    }
}

bool settings_power_fail_save(void) {
    if (!dirty) {
        return true;
    }
    uint32_t irq = save_and_disable_interrupts();
    bool ok = false;
    int slot = next_free();
    if (slot >= 0) {
        dirty = false;
        ok = write_record(slot);  // one page program, no erase
    }
    restore_interrupts(irq);
    return ok;
}

bool settings_dirty(void) {
    return dirty;
}

uint32_t settings_save_count(void) {
    return save_count;
}
