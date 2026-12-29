// DSP brick: I2S audio through PIO0 and DMA.
//
// RX and TX each use two DMA channels chained to each other (A -> B -> A ...), one per half of a ping-pong
// buffer. When RX channel i completes, block i has arrived; the interrupt (core 1) re-arms channel i, processes
// rx_buf[i] into tx_buf[i] and re-arms TX channel i. TX runs a few frames ahead of RX (it pre-fills the PIO FIFO),
// so TX channel i has already finished reading tx_buf[i] when RX channel i completes, and tx_buf[i] is played one
// block later. Added latency: 2 blocks (AUDIO_BLOCK = 32 frames: 1.3 ms) plus the codec's own.
//
// Everything in the interrupt path is in RAM (core 0 erases flash while core 1 runs, see settings.c).

#include "audio_io.h"

#include "board.h"
#include "fx.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/pio.h"
#include "hardware/structs/timer.h"
#include "i2s_duplex.pio.h"

_Static_assert(i2s_duplex_slave_BCLK_GPIO == PIN_I2S_BCLK, "PIO program and board.h disagree on BCLK");
_Static_assert(i2s_duplex_slave_LRCK_GPIO == PIN_I2S_LRCK, "PIO program and board.h disagree on LRCK");
_Static_assert(AUDIO_BLOCK <= FX_BLOCK_MAX, "AUDIO_BLOCK larger than the engine's buffers");

#define AUDIO_PIO pio0
#define BLOCK_US ((AUDIO_BLOCK * 1000000u) / AUDIO_FS)
#define LOAD_SCALE ((100u << 16) / BLOCK_US)  // percent per microsecond, Q16: no division in the interrupt

static uint32_t rx_buf[2][AUDIO_BLOCK] __attribute__((aligned(8)));
static uint32_t tx_buf[2][AUDIO_BLOCK] __attribute__((aligned(8)));
static int ch_rx[2];
static int ch_tx[2];
static uint audio_sm;

static volatile uint32_t stat_blocks;
static volatile uint32_t stat_overruns;
static volatile uint32_t stat_load_x256;  // smoothed load, percent x 256
static volatile uint32_t stat_load_max;

static void __not_in_flash_func(audio_dma_irq)(void) {
    for (int i = 0; i < 2; i++) {
        uint32_t mask = 1u << ch_rx[i];
        if (!(dma_hw->ints1 & mask)) {
            continue;
        }
        dma_hw->ints1 = mask;
        int other = 1 - i;
        if (dma_hw->ints1 & (1u << ch_rx[other])) {
            stat_overruns++;  // the other half completed too: we are a whole block late
        }
        // re-arm both channels of this half for their next turn (the chain re-triggers them)
        dma_hw->ch[ch_rx[i]].write_addr = (uintptr_t)rx_buf[i];
        dma_hw->ch[ch_tx[i]].read_addr = (uintptr_t)tx_buf[i];

        uint32_t t0 = timer_hw->timerawl;
        fx_engine_process(rx_buf[i], tx_buf[i], AUDIO_BLOCK);
        uint32_t us = timer_hw->timerawl - t0;

        uint32_t pct = (us * LOAD_SCALE) >> 16;
        stat_load_x256 = stat_load_x256 - (stat_load_x256 >> 5) + ((pct << 8) >> 5);
        if (pct > stat_load_max) {
            stat_load_max = pct;
        }
        stat_blocks++;
    }
}

static void setup_channel(int ch, int chain_to, bool is_rx, void *buf) {
    dma_channel_config c = dma_channel_get_default_config((uint)ch);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
    channel_config_set_dreq(&c, pio_get_dreq(AUDIO_PIO, audio_sm, !is_rx));
    channel_config_set_chain_to(&c, (uint)chain_to);
    channel_config_set_high_priority(&c, true);
    if (is_rx) {
        channel_config_set_read_increment(&c, false);
        channel_config_set_write_increment(&c, true);
        dma_channel_configure((uint)ch, &c, buf, &AUDIO_PIO->rxf[audio_sm], AUDIO_BLOCK, false);
    } else {
        channel_config_set_read_increment(&c, true);
        channel_config_set_write_increment(&c, false);
        dma_channel_configure((uint)ch, &c, &AUDIO_PIO->txf[audio_sm], buf, AUDIO_BLOCK, false);
    }
}

void audio_start(void) {
    // BCLK / LRCK: inputs driven by the codec
    gpio_init(PIN_I2S_BCLK);
    gpio_set_dir(PIN_I2S_BCLK, GPIO_IN);
    gpio_init(PIN_I2S_LRCK);
    gpio_set_dir(PIN_I2S_LRCK, GPIO_IN);

    audio_sm = (uint)pio_claim_unused_sm(AUDIO_PIO, true);
    uint offset = pio_add_program(AUDIO_PIO, &i2s_duplex_slave_program);
    i2s_duplex_slave_program_init(AUDIO_PIO, audio_sm, offset, PIN_I2S_DSDIN, PIN_I2S_ASDOUT);

    for (int i = 0; i < 2; i++) {
        ch_rx[i] = dma_claim_unused_channel(true);
        ch_tx[i] = dma_claim_unused_channel(true);
    }
    for (int i = 0; i < 2; i++) {
        setup_channel(ch_rx[i], ch_rx[1 - i], true, rx_buf[i]);
        setup_channel(ch_tx[i], ch_tx[1 - i], false, tx_buf[i]);
        dma_channel_set_irq1_enabled((uint)ch_rx[i], true);
    }

    // this runs on core 1, so the interrupt is taken by core 1
    irq_set_exclusive_handler(DMA_IRQ_1, audio_dma_irq);
    irq_set_priority(DMA_IRQ_1, 0);
    irq_set_enabled(DMA_IRQ_1, true);

    dma_start_channel_mask((1u << ch_rx[0]) | (1u << ch_tx[0]));
    pio_sm_set_enabled(AUDIO_PIO, audio_sm, true);
}

void audio_get_stats(audio_stats_t *out) {
    out->blocks = stat_blocks;
    out->overruns = stat_overruns;
    out->load_pct = stat_load_x256 >> 8;
    out->load_max_pct = stat_load_max;
}

void audio_stats_reset_max(void) {
    stat_load_max = 0;
}
