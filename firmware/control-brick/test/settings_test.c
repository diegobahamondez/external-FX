// Control brick: host test of the settings store (src/settings.c) on a simulated NOR flash.
//
//   python firmware/control-brick/test/run_tests.py    (builds and runs this too)
//
// Checks: blank flash, garbage flash, the firmware 0.1 / 0.2 record, 100 saves (the newest always loads), the
// power-fail save never erases, and a program cut short by a power loss keeps the previous record.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hardware/flash.h"
#include "settings.h"

uint8_t host_flash[PICO_FLASH_SIZE_BYTES];
static int erases, programs;
static long cut_after = -1;  // bytes a program writes before the "power loss", -1 = all

void flash_range_erase(uint32_t offs, size_t count) {
    memset(host_flash + offs, 0xFF, count);
    erases++;
}

void flash_range_program(uint32_t offs, const uint8_t *data, size_t count) {
    size_t n = (cut_after >= 0 && (size_t)cut_after < count) ? (size_t)cut_after : count;
    for (size_t i = 0; i < n; i++) {
        host_flash[offs + i] &= data[i];
    }
    programs++;
}

void psram_restore(void) {}

static int failures;
#define CHECK(c, name)                                                                   \
    do {                                                                                 \
        if (!(c)) {                                                                      \
            failures++;                                                                  \
            fprintf(stderr, "FAIL: %s (%s:%d)\n", name, __FILE__, __LINE__);             \
        }                                                                                \
    } while (0)

static uint32_t now_ms;

static void change_and_save(settings_t *s, uint16_t bpm_x10) {
    s->bpm_x10 = bpm_x10;
    settings_changed(s);
    now_ms += 3001;
    settings_poll(now_ms, false);
}

static uint16_t reload_bpm(void) {
    settings_t r;
    settings_load(&r);
    return r.bpm_x10;
}

int main(void) {
    settings_t s;

    // blank flash: defaults, then a save loads back
    memset(host_flash, 0xFF, sizeof(host_flash));
    settings_load(&s);
    CHECK(s.master_type == 1 && s.bpm_x10 == 0, "blank flash gives the defaults");
    change_and_save(&s, 1240);
    CHECK(reload_bpm() == 1240, "save and load");

    // 100 saves: the newest always loads; every power-fail save after them is a program without an erase
    int pf_erases = 0, pf_fail = 0, newest_bad = 0;
    for (int i = 0; i < 100; i++) {
        change_and_save(&s, (uint16_t)(1000 + i));
        if (reload_bpm() != 1000 + i) {
            newest_bad++;
        }
        s.bpm_x10 = (uint16_t)(5000 + i);  // a change, then the 12 V fails before the 3 s
        settings_changed(&s);
        int e0 = erases;
        if (!settings_power_fail_save()) {
            pf_fail++;
        }
        pf_erases += erases - e0;
        if (reload_bpm() != 5000 + i) {
            newest_bad++;
        }
    }
    int erases_100 = erases;
    CHECK(newest_bad == 0, "the newest record always loads (100 saves + 100 power-fail saves)");
    CHECK(pf_fail == 0 && pf_erases == 0, "power-fail save: one page program, never an erase");

    // a program cut short by a power loss: the previous record survives
    change_and_save(&s, 2000);
    cut_after = 40;  // seq and part of the settings written
    s.bpm_x10 = 2001;
    settings_changed(&s);
    settings_power_fail_save();
    cut_after = -1;
    CHECK(reload_bpm() == 2000, "interrupted write keeps the previous record");
    change_and_save(&s, 2002);
    CHECK(reload_bpm() == 2002, "saves go on after an interrupted write");

    // firmware 0.1 / 0.2 record (version 1, start of the last sector), nothing newer
    memset(host_flash, 0xFF, sizeof(host_flash));
    settings_t v1s;
    settings_defaults(&v1s);
    v1s.bpm_x10 = 1337;
    struct {
        uint32_t magic, version;
        settings_t s;
        uint32_t crc;
    } v1 = {0x43584643u, 1, v1s, 0};
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < sizeof(v1s); i++) {
        c ^= ((const uint8_t *)&v1s)[i];
        for (int k = 0; k < 8; k++) {
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
        }
    }
    v1.crc = ~c;
    memcpy(host_flash + PICO_FLASH_SIZE_BYTES - FLASH_SECTOR_SIZE, &v1, sizeof(v1));
    CHECK(reload_bpm() == 1337, "firmware 0.2 settings are read");
    settings_load(&s);
    change_and_save(&s, 1338);
    CHECK(reload_bpm() == 1338, "and replaced by a new record");

    // garbage in both sectors (never-written flash with old data): defaults, then saves work
    for (size_t i = PICO_FLASH_SIZE_BYTES - 2 * FLASH_SECTOR_SIZE; i < PICO_FLASH_SIZE_BYTES; i++) {
        host_flash[i] = (uint8_t)(rand() & 0xFF);
    }
    settings_load(&s);
    CHECK(s.master_type == 1 && s.bpm_x10 == 0, "garbage flash gives the defaults");
    change_and_save(&s, 1500);
    CHECK(reload_bpm() == 1500, "save after garbage");
    int e0 = erases;
    s.bpm_x10 = 1501;
    settings_changed(&s);
    CHECK(settings_power_fail_save() && erases == e0 && reload_bpm() == 1501, "power-fail save after garbage");

    printf("{\"settings_store\": {\"erases_per_100_saves\": %d, \"programs\": %d, \"failures\": %d}}\n", erases_100,
           programs, failures);
    return failures ? 1 : 0;
}
