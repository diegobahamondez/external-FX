// Control brick: PSRAM on QMI chip select 1. See psram.h.
//
// Sources: APS6404L-3SQR datasheet v2.3 (commands, ID, tCEM, page size) and the RP2350 datasheet, QMI chapter
// (direct mode, M1 timing / format registers). The sequence is the one the Pico ecosystem uses for this chip on
// the RP2350 (SparkFun sfe_psram.c, arduino-pico).
//
// Timing at clk_sys 150 MHz: SCK = 150 / 2 = 75 MHz (at most 84 MHz: the APS6404L's limit for linear bursts that
// cross a 1 kB page; the QMI also breaks bursts at 1 kB), CS low at most 8 us (tCEM, the DRAM refresh) = 18 x 64
// system clocks, CS high at least 50 ns = 8 clocks. Quad read EBh with 6 wait clocks, quad write 38h.

#include "psram.h"

#include <stdio.h>

#include "bigmem.h"
#include "board.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/regs/addressmap.h"
#include "hardware/structs/qmi.h"
#include "hardware/structs/xip_ctrl.h"
#include "hardware/sync.h"

#define PSRAM_MAX_SCK_HZ 84000000u
#define PSRAM_TCEM_MAX_NS 8000u
#define PSRAM_TCPH_MIN_NS 50u
#define PSRAM_BYTES (8u * 1024u * 1024u)
#define DIRECT_CLKDIV 30u  // 5 MHz for the commands in direct mode

#define CMD_QPI_EXIT 0xF5u
#define CMD_RESET_ENABLE 0x66u
#define CMD_RESET 0x99u
#define CMD_READ_ID 0x9Fu
#define CMD_QPI_ENTER 0x35u
#define CMD_QUAD_READ 0xEBu
#define CMD_QUAD_WRITE 0x38u
#define MFID_AP_MEMORY 0x0Du
#define KGD_PASS 0x5Du

#define PSRAM_UNCACHED ((volatile uint32_t *)(XIP_NOCACHE_NOALLOC_BASE + 0x01000000u))

typedef struct {
    uint32_t timing, rfmt, rcmd, wfmt, wcmd;
} m1_config_t;

static m1_config_t cfg;
static uint32_t size_bytes;
static char status[24] = "none";

// ---------------------------------------------------------------- direct mode (RAM: XIP is off meanwhile)
static void __no_inline_not_in_flash_func(direct_wait)(void) {
    while (qmi_hw->direct_csr & QMI_DIRECT_CSR_BUSY_BITS) {
    }
}

static void __no_inline_not_in_flash_func(direct_cmd)(uint32_t tx) {
    qmi_hw->direct_csr |= QMI_DIRECT_CSR_ASSERT_CS1N_BITS;
    qmi_hw->direct_tx = QMI_DIRECT_TX_NOPUSH_BITS | tx;
    while (!(qmi_hw->direct_csr & QMI_DIRECT_CSR_TXEMPTY_BITS)) {
    }
    direct_wait();
    qmi_hw->direct_csr &= ~QMI_DIRECT_CSR_ASSERT_CS1N_BITS;
}

static void __no_inline_not_in_flash_func(write_m1)(const m1_config_t *c) {
    qmi_hw->m[1].timing = c->timing;
    qmi_hw->m[1].rfmt = c->rfmt;
    qmi_hw->m[1].rcmd = c->rcmd;
    qmi_hw->m[1].wfmt = c->wfmt;
    qmi_hw->m[1].wcmd = c->wcmd;
}

// reset, ID (MFID, KGD, EID), QPI on and window 1 configured if the ID is right. Interrupts off.
static bool __no_inline_not_in_flash_func(setup_chip)(const m1_config_t *c, uint8_t id[3]) {
    qmi_hw->direct_csr = DIRECT_CLKDIV << QMI_DIRECT_CSR_CLKDIV_LSB | QMI_DIRECT_CSR_EN_BITS;
    direct_wait();  // the cool-down of the last XIP transfer

    // a warm reset can leave the chip in QPI mode: leave it (sent on four lines), then reset it
    direct_cmd(QMI_DIRECT_TX_OE_BITS | QMI_DIRECT_TX_IWIDTH_VALUE_Q << QMI_DIRECT_TX_IWIDTH_LSB | CMD_QPI_EXIT);
    direct_cmd(CMD_RESET_ENABLE);
    direct_cmd(CMD_RESET);

    // read ID: command, 3 address bytes, then MFID, KGD, EID
    qmi_hw->direct_csr |= QMI_DIRECT_CSR_ASSERT_CS1N_BITS;
    for (int i = 0; i < 7; i++) {
        qmi_hw->direct_tx = i == 0 ? CMD_READ_ID : 0xFFu;
        while (!(qmi_hw->direct_csr & QMI_DIRECT_CSR_TXEMPTY_BITS)) {
        }
        direct_wait();
        uint8_t b = (uint8_t)qmi_hw->direct_rx;
        if (i >= 4) {
            id[i - 4] = b;
        }
    }
    qmi_hw->direct_csr &= ~QMI_DIRECT_CSR_ASSERT_CS1N_BITS;

    bool ok = id[0] == MFID_AP_MEMORY && id[1] == KGD_PASS;
    if (ok) {
        direct_cmd(CMD_QPI_ENTER);
        write_m1(c);
    }
    qmi_hw->direct_csr = 0;
    return ok;
}

// ---------------------------------------------------------------- test
static uint32_t pattern(uint32_t i) {
    uint32_t x = i * 0x9E3779B1u + 0x7F4A7C15u;
    return x ^ (x >> 15);
}

// One pass over the test addresses: every address line (aliasing of a smaller chip, open or shorted address
// bits), 64 consecutive words (bursts on all four data lines) and a 4 kB-stride walk over the whole chip. Writes
// (check = false) or compares (check = true) pattern ^ flip; returns false at the first mismatch.
static bool test_pass(volatile uint32_t *m, uint32_t words, uint32_t flip, bool check) {
    for (uint32_t step = 0; step < 3; step++) {
        uint32_t first = step == 0 ? 4096u : (step == 1 ? 0u : 1024u + 7u);
        uint32_t i = first;
        while (i < words) {
            uint32_t want = pattern(i) ^ flip;
            if (check) {
                if (m[i] != want) {
                    return false;
                }
            } else {
                m[i] = want;
            }
            if (step == 0) {
                i = i + 1u < first + 64u ? i + 1u : words;
            } else if (step == 1) {
                i = i == 0 ? 1u : i << 1;  // 0, 1, 2, 4, ... words / 2
            } else {
                i += 1024u;
            }
        }
    }
    return true;
}

static bool memory_test(volatile uint32_t *m, uint32_t words) {
    for (uint32_t flip = 0; flip < 2; flip++) {
        uint32_t f = flip ? 0xFFFFFFFFu : 0u;  // every bit both ways
        test_pass(m, words, f, false);
        if (!test_pass(m, words, f, true)) {
            return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------- API
uint32_t psram_init(void) {
    uint32_t sys_hz = clock_get_hz(clk_sys);
    uint32_t clkdiv = (sys_hz + PSRAM_MAX_SCK_HZ - 1u) / PSRAM_MAX_SCK_HZ;
    uint32_t max_select = (uint32_t)((uint64_t)PSRAM_TCEM_MAX_NS * sys_hz / 1000000000u / 64u);
    uint32_t min_deselect = (uint32_t)(((uint64_t)PSRAM_TCPH_MIN_NS * sys_hz + 999999999u) / 1000000000u);
    if (max_select > 63u) {
        max_select = 63u;
    }
    if (min_deselect > 31u) {
        min_deselect = 31u;
    }
    cfg.timing = 1u << QMI_M1_TIMING_COOLDOWN_LSB
                 | QMI_M1_TIMING_PAGEBREAK_VALUE_1024 << QMI_M1_TIMING_PAGEBREAK_LSB
                 | 3u << QMI_M1_TIMING_SELECT_HOLD_LSB
                 | max_select << QMI_M1_TIMING_MAX_SELECT_LSB
                 | min_deselect << QMI_M1_TIMING_MIN_DESELECT_LSB
                 | 1u << QMI_M1_TIMING_RXDELAY_LSB
                 | clkdiv << QMI_M1_TIMING_CLKDIV_LSB;
    uint32_t quad = QMI_M1_RFMT_PREFIX_WIDTH_VALUE_Q << QMI_M1_RFMT_PREFIX_WIDTH_LSB
                    | QMI_M1_RFMT_ADDR_WIDTH_VALUE_Q << QMI_M1_RFMT_ADDR_WIDTH_LSB
                    | QMI_M1_RFMT_SUFFIX_WIDTH_VALUE_Q << QMI_M1_RFMT_SUFFIX_WIDTH_LSB
                    | QMI_M1_RFMT_DUMMY_WIDTH_VALUE_Q << QMI_M1_RFMT_DUMMY_WIDTH_LSB
                    | QMI_M1_RFMT_DATA_WIDTH_VALUE_Q << QMI_M1_RFMT_DATA_WIDTH_LSB
                    | QMI_M1_RFMT_PREFIX_LEN_VALUE_8 << QMI_M1_RFMT_PREFIX_LEN_LSB;
    cfg.rfmt = quad | QMI_M1_RFMT_DUMMY_LEN_VALUE_24 << QMI_M1_RFMT_DUMMY_LEN_LSB;  // 6 clocks on 4 lines
    cfg.rcmd = CMD_QUAD_READ;
    cfg.wfmt = quad;  // same field layout as RFMT, no dummy
    cfg.wcmd = CMD_QUAD_WRITE;

    gpio_set_function(PIN_PSRAM_CS, GPIO_FUNC_XIP_CS1);
    uint8_t id[3] = {0, 0, 0};
    uint32_t irq = save_and_disable_interrupts();
    bool ok = setup_chip(&cfg, id);
    restore_interrupts(irq);
    if (!ok) {
        if (id[0] == 0xFFu || id[0] == 0x00u) {
            snprintf(status, sizeof(status), "none");
        } else {
            snprintf(status, sizeof(status), "ID %02x/%02x FAIL", id[0], id[1]);
        }
        printf("psram: %s (MFID %02x KGD %02x)\n", status, id[0], id[1]);
        bigmem_attach(0, 0);
        return 0;
    }
    hw_set_bits(&xip_ctrl_hw->ctrl, XIP_CTRL_WRITABLE_M1_BITS);

    if (!memory_test(PSRAM_UNCACHED, PSRAM_BYTES / 4u)) {
        snprintf(status, sizeof(status), "test FAIL");
        printf("psram: APS6404L found (EID %02x) but the memory test failed: not used\n", id[2]);
        bigmem_attach(0, 0);
        return 0;
    }
    size_bytes = PSRAM_BYTES;
    snprintf(status, sizeof(status), "%lu MB", (unsigned long)(size_bytes >> 20));
    printf("psram: APS6404L %s, SCK %lu MHz, EID %02x\n", status, (unsigned long)(sys_hz / clkdiv / 1000000u), id[2]);
    bigmem_attach(PSRAM_UNCACHED, size_bytes / 4u);
    return size_bytes;
}

void __no_inline_not_in_flash_func(psram_restore)(void) {
    if (!size_bytes) {
        return;
    }
    write_m1(&cfg);
    hw_set_bits(&xip_ctrl_hw->ctrl, XIP_CTRL_WRITABLE_M1_BITS);
}

const char *psram_status(void) {
    return status;
}
