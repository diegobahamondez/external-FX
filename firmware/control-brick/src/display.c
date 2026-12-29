// Control brick: ST7789V2 display over SPI1 with DMA. See display.h.
//
// Panel facts to confirm on the first module (OI-30, test plan 3.6): landscape MADCTL (0x60 or 0xA0, the
// "rotate 180" setting swaps them), colour order (DISP_BGR) and inversion (IPS panels need INVON).

#include "display.h"

#include "board.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "hardware/spi.h"
#include "pico/time.h"

#define SPI_HZ 40000000  // 37.5 MHz from the 150 MHz peripheral clock; ST7789 write cycle 16 ns minimum
#define DISP_BGR 0
#define BL_WRAP 7499     // 150 MHz / 7500 = 20 kHz: no flicker, nothing audible

enum {
    CMD_SWRESET = 0x01,
    CMD_SLPOUT = 0x11,
    CMD_NORON = 0x13,
    CMD_INVON = 0x21,
    CMD_DISPON = 0x29,
    CMD_CASET = 0x2A,
    CMD_RASET = 0x2B,
    CMD_RAMWR = 0x2C,
    CMD_MADCTL = 0x36,
    CMD_COLMOD = 0x3A,
};

#define MADCTL_MY 0x80
#define MADCTL_MX 0x40
#define MADCTL_MV 0x20
#define MADCTL_BGR 0x08

static int dma_ch = -1;
static bool busy;

static void spi_format(uint bits) {
    spi_set_format(DISP_SPI, bits, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);
}

void display_wait(void) {
    if (!busy) {
        return;
    }
    dma_channel_wait_for_finish_blocking((uint)dma_ch);
    while (spi_is_busy(DISP_SPI)) {
        tight_loop_contents();
    }
    gpio_put(PIN_DISP_CS, 1);
    spi_format(8);
    busy = false;
}

static void command(uint8_t cmd, const uint8_t *data, size_t n) {
    display_wait();
    gpio_put(PIN_DISP_CS, 0);
    gpio_put(PIN_DISP_DC, 0);
    spi_write_blocking(DISP_SPI, &cmd, 1);
    if (n) {
        gpio_put(PIN_DISP_DC, 1);
        spi_write_blocking(DISP_SPI, data, n);
    }
    gpio_put(PIN_DISP_CS, 1);
}

void display_set_rotation(bool rotate180) {
    uint8_t mad = (uint8_t)((rotate180 ? (MADCTL_MY | MADCTL_MV) : (MADCTL_MX | MADCTL_MV)) | (DISP_BGR ? MADCTL_BGR : 0));
    command(CMD_MADCTL, &mad, 1);
}

void display_backlight(uint8_t percent) {
    if (percent > 100) {
        percent = 100;
    }
    pwm_set_gpio_level(PIN_DISP_BL, (uint16_t)((BL_WRAP + 1) * percent / 100));
}

void display_init(bool rotate180) {
    spi_init(DISP_SPI, SPI_HZ);
    spi_format(8);
    gpio_set_function(PIN_DISP_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_DISP_MOSI, GPIO_FUNC_SPI);
    const uint pins[] = {PIN_DISP_CS, PIN_DISP_DC, PIN_DISP_RST};
    for (unsigned i = 0; i < 3; i++) {
        gpio_init(pins[i]);
        gpio_put(pins[i], 1);
        gpio_set_dir(pins[i], GPIO_OUT);
    }

    // backlight off while the panel starts (the module's pull-up had it on since power-up)
    gpio_set_function(PIN_DISP_BL, GPIO_FUNC_PWM);
    uint slice = pwm_gpio_to_slice_num(PIN_DISP_BL);
    pwm_set_wrap(slice, BL_WRAP);
    pwm_set_gpio_level(PIN_DISP_BL, 0);
    pwm_set_enabled(slice, true);

    gpio_put(PIN_DISP_RST, 0);
    sleep_ms(10);
    gpio_put(PIN_DISP_RST, 1);
    sleep_ms(120);
    command(CMD_SWRESET, NULL, 0);
    sleep_ms(150);
    command(CMD_SLPOUT, NULL, 0);
    sleep_ms(120);
    const uint8_t colmod = 0x55;  // 16 bits per pixel
    command(CMD_COLMOD, &colmod, 1);
    display_set_rotation(rotate180);
    command(CMD_INVON, NULL, 0);
    command(CMD_NORON, NULL, 0);

    dma_ch = dma_claim_unused_channel(true);
    dma_channel_config c = dma_channel_get_default_config((uint)dma_ch);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_16);
    channel_config_set_dreq(&c, spi_get_dreq(DISP_SPI, true));
    channel_config_set_read_increment(&c, true);
    channel_config_set_write_increment(&c, false);
    dma_channel_configure((uint)dma_ch, &c, &spi_get_hw(DISP_SPI)->dr, NULL, 0, false);

    // clear to black before the panel shows anything
    static uint16_t black[DISP_W];
    for (int y = 0; y < DISP_H; y++) {
        display_blit(0, y, DISP_W, 1, black);
        display_wait();
    }
    command(CMD_DISPON, NULL, 0);
}

void display_blit(int x, int y, int w, int h, const uint16_t *pixels) {
    if (w <= 0 || h <= 0) {
        return;
    }
    display_wait();
    uint8_t ca[4] = {(uint8_t)(x >> 8), (uint8_t)x, (uint8_t)((x + w - 1) >> 8), (uint8_t)(x + w - 1)};
    uint8_t ra[4] = {(uint8_t)(y >> 8), (uint8_t)y, (uint8_t)((y + h - 1) >> 8), (uint8_t)(y + h - 1)};
    command(CMD_CASET, ca, 4);
    command(CMD_RASET, ra, 4);
    gpio_put(PIN_DISP_CS, 0);
    gpio_put(PIN_DISP_DC, 0);
    uint8_t wr = CMD_RAMWR;
    spi_write_blocking(DISP_SPI, &wr, 1);
    gpio_put(PIN_DISP_DC, 1);
    spi_format(16);
    busy = true;
    dma_channel_transfer_from_buffer_now((uint)dma_ch, pixels, (uint32_t)(w * h));
}
