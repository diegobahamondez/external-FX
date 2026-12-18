// DSP brick: I2S audio through PIO0 and four DMA channels (ping-pong in each direction).
// audio_start() must run on core 1: the DMA interrupt, and with it all audio processing, then runs there.

#ifndef AUDIO_IO_H
#define AUDIO_IO_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t blocks;         // audio blocks processed since start (0 = no BCLK / LRCK from the codec)
    uint32_t overruns;       // blocks where processing fell a whole block behind
    uint32_t load_pct;       // processing time / block time, smoothed
    uint32_t load_max_pct;   // worst block since the last audio_stats_reset_max()
} audio_stats_t;

void audio_start(void);
void audio_get_stats(audio_stats_t *out);
void audio_stats_reset_max(void);

#endif
