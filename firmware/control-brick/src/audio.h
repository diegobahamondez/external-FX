// Control brick: master-effect audio on core 1 (RET -> codec -> effect -> codec -> wet summer -> FX OUT).
//
// The I2S path is the DSP brick's (firmware/dsp-brick/src/i2s_duplex.pio, same pins): PIO0 as an I2S slave to
// the ES8388, four DMA channels ping-ponging 32-frame blocks, the DMA interrupt on core 1 runs the engine.
// audio_start() must run on core 1. Everything on the interrupt path is in RAM (core 0 erases flash for the
// settings while it runs).

#ifndef AUDIO_H
#define AUDIO_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t blocks;        // blocks processed (0 = no BCLK / LRCK from the codec)
    uint32_t overruns;      // blocks where processing fell a whole block behind
    uint32_t load_pct;      // processing time / block time, smoothed
    uint32_t load_max_pct;  // worst block since audio_stats_reset_max()
} audio_stats_t;

void audio_start(void);
void audio_get_stats(audio_stats_t *out);
void audio_stats_reset_max(void);

// The audio clock: frame index of a block start and the timer (microseconds, low 32 bits) when it was
// processed. Core 0 converts beat times to frames with it. Returns false before the first block.
bool audio_clock(uint32_t *frame, uint32_t *time_us);

#endif
