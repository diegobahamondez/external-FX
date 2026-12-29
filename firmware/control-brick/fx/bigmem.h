// Control brick: long audio memory for the master effects (the 8 MB PSRAM U9 on QMI CS1, schematic rev 0.8).
//
// The board code (src/psram.c) maps the PSRAM and attaches it here; the host tests attach a plain array. Without
// it (no PSRAM fitted or it failed its test) bigmem_frames() is 0 and the effects fall back to the SRAM arena.
//
// Memory is in stereo frames: one 32-bit word per frame, left << 16 | right, so one PSRAM access moves a frame.
// Core 1 uses the uncached window: an access is one QSPI transaction (about 0.3-0.4 us at 75 MHz), and the 16 kB
// XIP cache stays with core 0's code in flash.
//
// Flash writes take the QSPI bus away from the PSRAM for about 50 ms. Core 0 calls bigmem_hold(true) first and
// bigmem_hold(false) afterwards; from the next audio block until the release, core 1's effects see
// bigmem_block_ok == false and do not touch the memory. bigmem_busy() tells core 0 whether an effect is using
// it right now (the settings save waits for the repeat to stop instead of cutting a hole into it).

#ifndef BIGMEM_H
#define BIGMEM_H

#include <stdbool.h>
#include <stdint.h>

#include "dsp_core.h"

// regions: fixed, so loading another effect never moves a buffer core 1 might still be reading
typedef enum {
    BIGMEM_REPEAT = 0,  // beat repeat: first half (4 MB, 21.8 s of stereo at 48 kHz)
    BIGMEM_SPARE,       // second half: free (echo longer than 0.9 s, later)
    BIGMEM_REGIONS,
} bigmem_region_t;

// core 0, before the audio starts. words = 0 detaches.
void bigmem_attach(volatile uint32_t *base, uint32_t words);

// stereo frames of a region, 0 without PSRAM
uint32_t bigmem_frames(bigmem_region_t r);
volatile uint32_t *bigmem_region(bigmem_region_t r);
uint32_t bigmem_bytes(void);  // all of it, for the Info menu

// core 0: hold (true) blocks core 1's access from its next block on and waits (up to 3 ms) until core 1 has
// acknowledged it; the bus is then free for flash_range_erase / program. Release with false.
void bigmem_hold(bool on);
bool bigmem_busy(void);

// core 1, at the start of every block (audio.c): takes the hold request
void bigmem_begin_block(void);

// core 1, during a block: false while core 0 holds the bus
extern bool bigmem_block_ok;

// core 1, every block: the effect is armed, recording or playing from the memory. bigmem_busy() follows it one
// block later and drops when no effect reports (stopped, unloaded); with no audio blocks it keeps its last value.
void bigmem_set_busy(bool on);

static inline uint32_t bigmem_pack(int32_t l, int32_t r) {
    return ((uint32_t)(uint16_t)(int16_t)l << 16) | (uint16_t)(int16_t)r;
}

#endif
