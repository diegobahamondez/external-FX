// Control brick: long audio memory (PSRAM). See bigmem.h.

#include "bigmem.h"

#ifdef DSP_TARGET_RP2040
#include "pico/time.h"
#endif

static volatile uint32_t *mem_base;
static uint32_t mem_words;

static volatile uint32_t hold_req;              // core 0 -> core 1
static volatile uint32_t hold_ack DSP_RAMDATA;  // core 1 -> core 0
static volatile uint32_t busy DSP_RAMDATA;      // core 1 -> core 0: an effect used the memory last block
static bool used DSP_RAMDATA;                   // core 1: ... in this block
bool bigmem_block_ok DSP_RAMDATA = true;

void bigmem_attach(volatile uint32_t *base, uint32_t words) {
    mem_base = words ? base : 0;
    mem_words = words;
}

uint32_t bigmem_frames(bigmem_region_t r) {
    if (!mem_base || r >= BIGMEM_REGIONS) {
        return 0;
    }
    return mem_words / BIGMEM_REGIONS;
}

volatile uint32_t *bigmem_region(bigmem_region_t r) {
    if (!mem_base || r >= BIGMEM_REGIONS) {
        return 0;
    }
    return mem_base + (uint32_t)r * (mem_words / BIGMEM_REGIONS);
}

uint32_t bigmem_bytes(void) {
    return mem_words * 4u;
}

void bigmem_hold(bool on) {
    if (!on) {
        DSP_DMB();
        hold_req = 0;
        return;
    }
    hold_ack = 0;
    DSP_DMB();
    hold_req = 1;
    DSP_DMB();
#ifdef DSP_TARGET_RP2040
    // A block that started before the request finishes within 0.67 ms and the next one acknowledges it. No
    // acknowledgement in 3 ms: no audio is running, and any block that starts later sees the request first.
    uint64_t until = time_us_64() + 3000u;
    while (!hold_ack && time_us_64() < until) {
    }
#endif
}

bool bigmem_busy(void) {
    return busy != 0;
}

void DSP_RAMFUNC(bigmem_begin_block)(void) {
    // an effect that was unloaded or muted does not report: busy drops after one block
    busy = used ? 1u : 0u;
    used = false;
    bool held = hold_req != 0;
    DSP_DMB();
    bigmem_block_ok = !held;
    if (held) {
        hold_ack = 1;
    }
}

void DSP_RAMFUNC(bigmem_set_busy)(bool on) {
    if (on) {
        used = true;
    }
}
