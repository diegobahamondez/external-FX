// Control brick: the beat clock as the audio core sees it.
//
// Core 0 owns the tempo (logic/tempo.c) in microseconds. Core 1 runs the master effect in audio frames
// (48 kHz, counted from the first I2S block). Core 0 converts the beat clock to frames and publishes it here
// through a seqlock; core 1 takes a copy at the start of every block (audio.c) and the effects read
// transport_block, never the shared copy. Everything core 1 touches is in RAM.

#ifndef TRANSPORT_H
#define TRANSPORT_H

#include <stdbool.h>
#include <stdint.h>

#include "dsp_core.h"

typedef struct {
    uint32_t period_q8;     // frames per beat x 256; 0 = no tempo
    uint32_t anchor_frame;  // audio frame of a beat (modulo 2^32)
    uint32_t engaged;       // master effect engaged: input gate open, beat repeat running
} transport_t;

// core 0
void transport_publish(const transport_t *t);

// core 1, at the start of a block: copies the latest published clock into transport_block (if one is
// complete) and records the block's first frame
void transport_begin_block(uint32_t first_frame);

// what the effects read during a block (core 1 only)
extern transport_t transport_block;
extern uint32_t transport_block_frame;

// position of `frame` within a grid of `len` frames (len > 0) aligned to the anchor: 0 .. len - 1
static inline uint32_t transport_grid_pos(const transport_t *t, uint32_t frame, uint32_t len) {
    return (frame - t->anchor_frame) % len;
}

#endif
