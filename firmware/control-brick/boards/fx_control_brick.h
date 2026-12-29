// Pico SDK board header: control brick (kicad/control, schematic rev 0.7). RP2350B (QFN-80, 48 GPIO), 12 MHz
// crystal X322512MSB4SI with 33 pF, W25Q128JV 16 MB flash, UART TX on GPIO36 (J7). From rev 0.8 an APS6404L
// 8 MB PSRAM on QSPI chip select 1 (GPIO0): set up by the firmware (src/psram.c), not by the SDK or boot ROM.

// pico_cmake_set PICO_PLATFORM=rp2350-arm-s

#ifndef _BOARDS_FX_CONTROL_BRICK_H
#define _BOARDS_FX_CONTROL_BRICK_H

#define FX_CONTROL_BRICK

// --- RP2350 VARIANT ---
#define PICO_RP2350A 0  // RP2350B: GPIO0-47, ADC on GPIO40-47

// --- UART: debug TX on J7 pin 4. GPIO36 is UART1 TX. No RX (GPIO37 is reserved for MIDI / sync in).
#define PICO_DEFAULT_UART 1
#define PICO_DEFAULT_UART_TX_PIN 36

// no PICO_DEFAULT_LED_PIN: the panel LEDs belong to the firmware

// --- FLASH: W25Q128JVS
#define PICO_BOOT_STAGE2_CHOOSE_W25Q080 1
#ifndef PICO_FLASH_SPI_CLKDIV
#define PICO_FLASH_SPI_CLKDIV 2
#endif
// pico_cmake_set_default PICO_FLASH_SIZE_BYTES = (16 * 1024 * 1024)
#ifndef PICO_FLASH_SIZE_BYTES
#define PICO_FLASH_SIZE_BYTES (16 * 1024 * 1024)
#endif

// --- CRYSTAL: 33 pF instead of Raspberry Pi's 15 pF (OI-22): the longer start-up the hardware design guide
// recommends for slow crystals. Tune at bring-up (test plan 3.5).
#ifndef PICO_XOSC_STARTUP_DELAY_MULTIPLIER
#define PICO_XOSC_STARTUP_DELAY_MULTIPLIER 64
#endif

// pico_cmake_set_default PICO_RP2350_A2_SUPPORTED = 1
#ifndef PICO_RP2350_A2_SUPPORTED
#define PICO_RP2350_A2_SUPPORTED 1
#endif

#endif
