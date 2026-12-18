// Control brick: the beat clock shared with the audio core. See transport.h.

#include "transport.h"

static transport_t published;
static volatile uint32_t published_seq;

transport_t transport_block DSP_RAMDATA;
uint32_t transport_block_frame DSP_RAMDATA;
static uint32_t seen_seq DSP_RAMDATA;

void transport_publish(const transport_t *t) {
    published_seq++;  // odd: write in progress
    DSP_DMB();
    published = *t;
    DSP_DMB();
    published_seq++;
}

void DSP_RAMFUNC(transport_begin_block)(uint32_t first_frame) {
    transport_block_frame = first_frame;
    uint32_t seq = published_seq;
    if (seq == seen_seq || (seq & 1u)) {
        return;
    }
    DSP_DMB();
    const volatile uint32_t *src = (const volatile uint32_t *)&published;
    uint32_t copy[sizeof(transport_t) / sizeof(uint32_t)];
    for (unsigned i = 0; i < sizeof(copy) / sizeof(copy[0]); i++) {
        copy[i] = src[i];
    }
    DSP_DMB();
    if (published_seq != seq) {
        return;  // core 0 wrote meanwhile: next block
    }
    seen_seq = seq;
    uint32_t *dst = (uint32_t *)&transport_block;
    for (unsigned i = 0; i < sizeof(copy) / sizeof(copy[0]); i++) {
        dst[i] = copy[i];
    }
}
