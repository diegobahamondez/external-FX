// Pico SDK board header: DSP brick (kicad/reverb, rev 0.2). RP2040, 12 MHz crystal, W25Q128JV 16 MB flash.

// pico_cmake_set PICO_PLATFORM=rp2040

#ifndef _BOARDS_FX_DSP_BRICK_H
#define _BOARDS_FX_DSP_BRICK_H

#define FX_DSP_BRICK

// UART0 TX on GP0 (debug header J3). No RX pin is wired.
#define PICO_DEFAULT_UART 0
#define PICO_DEFAULT_UART_TX_PIN 0

#define PICO_DEFAULT_LED_PIN 25

// W25Q128JVSIQ: the W25Q080 boot stage 2 drives the W25Q family in QSPI mode
#define PICO_BOOT_STAGE2_CHOOSE_W25Q080 1
#define PICO_FLASH_SPI_CLKDIV 2

// pico_cmake_set_default PICO_FLASH_SIZE_BYTES = (16 * 1024 * 1024)
#ifndef PICO_FLASH_SIZE_BYTES
#define PICO_FLASH_SIZE_BYTES (16 * 1024 * 1024)
#endif

// X322512MSB4SI with 33 pF: give the crystal the longer start-up the RP2040 hardware design guide recommends
#define PICO_XOSC_STARTUP_DELAY_MULTIPLIER 64

#define PICO_RP2040_B0_SUPPORTED 0

// 200 MHz system clock: officially supported since SDK 2.1.1; the SDK raises the core regulator to 1.15 V itself.
// The hall reverb needs about 2200 cycles a sample (estimate from the M0+ code, test/README.md): 53 % of the
// 4167 available at 200 MHz, 80 % at 133 MHz. QSPI flash at 200 / 2 = 100 MHz (W25Q128JV: 133 MHz max).
#define PICO_USE_FASTEST_SUPPORTED_CLOCK 1

#endif
