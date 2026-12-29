// Control brick: the beat clock as the audio core sees it.
//
// Core 0 owns the tempo (logic/tempo.c) in microseconds. Core 1 runs the master effect in audio frames
// (48 kHz, counted from the first I2S block). Core 0 converts the beat clock to frames and publishes it here
// through a seqlock; core 1 takes a copy at the start of every block (audio.c) and the effects read
// transport_block, never the shared copy. Everything core 1 touches is in RAM.
//
// The anchor is the start of the current 4-bar phrase (a beat whose count in the tempo is a multiple of 16), not
// the latest beat: a grid of up to 16 beats (filter sweeps, repeat slices of 1-4 bars) keeps its phase while the
// anchor stays put, and the next anchor lands on a point of the same grid. Bars count from beat 0 of the tempo:
// the first tap of a TAP sequence is the "one".

#ifndef TRANSPORT_H
#define TRANSPORT_H

#include <stdbool.h>
#include <stdint.h>

#include "dsp_core.h"

typedef struct {
    uint32_t period_q8;     // frames per beat x 256; 0 = no tempo
    uint32_t anchor_frame;  // audio frame of the latest phrase start (modulo 2^32)
    uint32_t engaged;       // master effect engaged: input gate open, beat repeat running
} transport_t;

#define TRANSPORT_PHRASE_BEATS 16

// core 0
void transport_publish(const transport_t *t);

// core 0: the anchor from the latest beat: its audio frame, its count in the tempo (tempo_beat_at) and the beat
// period in frames
uint32_t transport_phrase_anchor(uint32_t beat_frame, int64_t beat_index, double period_frames);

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

// true when the grid position wrapped since the previous frame (`*last` holds that position; start it at
// UINT32_MAX). A drop of more than half the grid is a boundary; a frame or two of anchor jitter between core 0's
// publications is not, and a boundary is not missed when the anchor moves a frame past it.
static inline bool transport_grid_wrapped(uint32_t pos, uint32_t len, uint32_t *last) {
    uint32_t prev = *last;
    *last = pos;
    return prev != UINT32_MAX && pos < prev && prev - pos > len / 2;
}

#endif
