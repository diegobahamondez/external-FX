// Control brick: master-effect audio on core 1. See audio.h.
//
// Per block (DMA interrupt, core 1, RAM only):
//   1. frame counter and audio clock for core 0 (seqlock)
//   2. transport_begin_block(): the beat clock and the engaged flag from core 0; bigmem_begin_block(): the
//      PSRAM hold for a flash write
//   3. input gate: the RET signal into the effect ramps open (5 ms) while the master effect is engaged and
//      closed when it is not. Closing it lets echo and reverb tails ring out: the "echo-out".
//   4. fx_engine_process(): the DSP brick's engine with the master effect table (fx/master_table.c)

#include "audio.h"

#include "bigmem.h"
#include "board.h"
#include "fx.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/pio.h"
#include "hardware/structs/timer.h"
#include "i2s_duplex.pio.h"
#include "transport.h"

_Static_assert(i2s_duplex_slave_BCLK_GPIO == PIN_I2S_BCLK, "PIO program and board.h disagree on BCLK");
_Static_assert(i2s_duplex_slave_LRCK_GPIO == PIN_I2S_LRCK, "PIO program and board.h disagree on LRCK");
_Static_assert(AUDIO_BLOCK <= FX_BLOCK_MAX, "AUDIO_BLOCK larger than the engine's buffers");

#define AUDIO_PIO pio0
#define BLOCK_US ((AUDIO_BLOCK * 1000000u) / AUDIO_FS)
#define LOAD_SCALE ((100u << 16) / BLOCK_US)
#define GATE_STEP (32768 / 240)  // Q15 per frame: 5 ms from closed to open

static uint32_t rx_buf[2][AUDIO_BLOCK] __attribute__((aligned(8)));
static uint32_t tx_buf[2][AUDIO_BLOCK] __attribute__((aligned(8)));
static uint32_t gated[AUDIO_BLOCK];
static int ch_rx[2];
static int ch_tx[2];
static uint audio_sm;

static uint32_t frame_counter;
static int32_t gate_q15;

static volatile uint32_t clock_seq;
static volatile uint32_t clock_frame;
static volatile uint32_t clock_us;

static volatile uint32_t stat_blocks;
static volatile uint32_t stat_overruns;
static volatile uint32_t stat_load_x256;
static volatile uint32_t stat_load_max;

static void __not_in_flash_func(apply_gate)(const uint32_t *rx, uint32_t *out, bool open) {
    int32_t target = open ? 32767 : 0;
    int32_t g = gate_q15;
    if (g == target) {
        if (open) {
            for (int k = 0; k < AUDIO_BLOCK; k++) {
                out[k] = rx[k];
            }
        } else {
            for (int k = 0; k < AUDIO_BLOCK; k++) {
                out[k] = 0;
            }
        }
        return;
    }
    for (int k = 0; k < AUDIO_BLOCK; k++) {
        if (g < target) {
            g = g + GATE_STEP > target ? target : g + GATE_STEP;
        } else if (g > target) {
            g = g - GATE_STEP < target ? target : g - GATE_STEP;
        }
        int32_t l = ((int32_t)(int16_t)(rx[k] >> 16) * g) >> 15;
        int32_t r = ((int32_t)(int16_t)(rx[k] & 0xFFFFu) * g) >> 15;
        out[k] = ((uint32_t)(uint16_t)l << 16) | (uint16_t)r;
    }
    gate_q15 = g;
}

static void __not_in_flash_func(audio_dma_irq)(void) {
    for (int i = 0; i < 2; i++) {
        uint32_t mask = 1u << ch_rx[i];
        if (!(dma_hw->ints1 & mask)) {
            continue;
        }
        dma_hw->ints1 = mask;
        if (dma_hw->ints1 & (1u << ch_rx[1 - i])) {
            stat_overruns++;
        }
        dma_hw->ch[ch_rx[i]].write_addr = (uintptr_t)rx_buf[i];
        dma_hw->ch[ch_tx[i]].read_addr = (uintptr_t)tx_buf[i];

        uint32_t t0 = timer0_hw->timerawl;
        clock_seq++;
        __asm volatile("dmb" ::: "memory");
        clock_frame = frame_counter;
        clock_us = t0;
        __asm volatile("dmb" ::: "memory");
        clock_seq++;

        transport_begin_block(frame_counter);
        bigmem_begin_block();
        apply_gate(rx_buf[i], gated, transport_block.engaged != 0);
        fx_engine_process(gated, tx_buf[i], AUDIO_BLOCK);
        frame_counter += AUDIO_BLOCK;

        uint32_t us = timer0_hw->timerawl - t0;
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

bool audio_clock(uint32_t *frame, uint32_t *time_us) {
    if (stat_blocks == 0) {
        return false;
    }
    for (int tries = 0; tries < 8; tries++) {
        uint32_t s = clock_seq;
        if (s & 1u) {
            continue;
        }
        __asm volatile("dmb" ::: "memory");
        uint32_t f = clock_frame;
        uint32_t t = clock_us;
        __asm volatile("dmb" ::: "memory");
        if (clock_seq == s) {
            *frame = f;
            *time_us = t;
            return true;
        }
    }
    return false;
}
