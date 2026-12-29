// Control brick (kicad/control, schematic rev 0.8): pins and fixed hardware facts.
// Source: kicad/control/control.net (checked 18 Dec 2026 against U8's pins) and docs/design/control-brick.md
// section 2. Change the schematic first, then this file.

#ifndef BOARD_H
#define BOARD_H

// ---- debug header J7: GND, SWCLK, SWDIO, UART TX
#define LOG_UART uart1
#define PIN_UART_TX 36

// ---- PSRAM U9 APS6404L-3SQR-SN 8 MB (fitted from rev 0.8): on the QSPI bus, XIP_CS1n on GPIO0, 10 k pull-up
//      R64. src/psram.c maps it; the beat repeat records into it (fx/bigmem.h).
#ifndef PIN_PSRAM_CS
#define PIN_PSRAM_CS 0
#endif

// ---- codec: ES8388 on I2C1, 2.2 k pull-ups to +3V3, CE low -> 0x10 (same names as the DSP brick: es8388.c)
#define CODEC_I2C i2c1
#define PIN_CODEC_SDA 2
#define PIN_CODEC_SCL 3
#define CODEC_I2C_ADDR 0x10
#define CODEC_I2C_HZ 100000

// ---- brick bus (ICD-1): 5 V logic, pull-ups on this board. GPIO0-39 are 5 V tolerant while +3V3 is up;
//      their internal pulls stay off (the 4.7 k / 10 k to +5V set the levels).
#define BUS_I2C i2c0
#define PIN_BUS_SDA 4     // 4.7 k to +5V (R11)
#define PIN_BUS_SCL 5     // 4.7 k to +5V (R12)
#define BUS_I2C_HZ 100000 // ICD-1 5
#define PIN_SEL1 6        // SEL1-SEL5 on GPIO6-10: open drain, 4.7 k to +5V, 1 k to the connector
#define BUS_SEL_COUNT 5
#define PIN_SYNC_OFF 11   // open drain: low = the control brick sets the tempo
#define PIN_CLK_COUNT 13  // PWM6 B input, 2.2 k to +5V (R13): counts a PT2399 brick's clock / 16

// ---- display module HS20S010B on J8 (ST7789V2, SPI1, 240 x 320)
#define DISP_SPI spi1
#define PIN_DISP_RST 12
#define PIN_DISP_SCK 14
#define PIN_DISP_MOSI 15
#define PIN_DISP_DC 16
#define PIN_DISP_CS 17   // plain GPIO (GPIO17 is SPI0's CSn, not SPI1's)
#define PIN_DISP_BL 24   // PWM4 A to the module's backlight transistor (10 k pull-up there: on while floating)

// ---- I2S: the codec is the clock master (BCLK, LRCK are inputs here), same pins as the DSP brick
#define PIN_I2S_BCLK 18
#define PIN_I2S_LRCK 19
#define PIN_I2S_DSDIN 20   // to the codec (DAC data)
#define PIN_I2S_MCLK 21    // GPOUT0: 12 MHz crystal clock to the codec
#define PIN_I2S_ASDOUT 22  // from the codec (ADC data)

// ---- bypass relay and power fail (rev 0.8, design 6a, src/power.c)
#define PIN_RELAY_EN 23  // R83 4.7 k to Q1's gate, R84 100 k to GND: high = K1 on = the stack in the signal path
#define PIN_PWR_OK 47    // U10B, R90 10 k to +3V3: low = 12 V below about 10.0 V (re-arms above 10.3 V)
// 0 on a bench board without U10: PWR_OK is then taken as always high (no power-fail save, saves never blocked)
#ifndef BOARD_HAS_PWR_OK
#define BOARD_HAS_PWR_OK 1
#endif

// ---- USB-C J9 (rev 0.8, design 2a, src/usb.c): D+ / D- through R91 / R92 27 ohm
#define PIN_VBUS_DET 39  // VBUS / 2 (R95 / R96 100 k): high = a host supplies VBUS; no internal pulls

// ---- panel
#define PIN_LED_BEAT 25  // red, through 330 ohm, active high
#define PIN_LED_SYNC 26  // yellow
#define PIN_LED_AUTO 27  // green
#define PIN_TAP 28       // SW1 (Omron B3F-5050) to GND through 1 k, 10 k pull-up (R68)
#define PIN_BTN_SYNC 29  // SW2 to GND, internal pull-up
#define PIN_BTN_AUTO 30  // SW3 to GND, internal pull-up
#define PIN_ENC_A 31     // 10 k pull-up + 10 nF
#define PIN_ENC_B 32
#define PIN_ENC_SW 33    // 10 k pull-up
#define ENC_REVERSE 0    // 1 if clockwise counts down on the first board (A / B order of the EC11E footprint)
#define PIN_BTN_FX 34    // SW6 FX ON to GND, internal pull-up (rev 0.8, CTL-015)
#define PIN_LED_FX 35    // D6 red, through 330 ohm (R98), active high: the master effect is engaged

// ---- free in rev 0.8: GPIO1, 37, 38 (UART1 RX / TX for a MIDI port later), 46

// ---- ADC (GPIO40-47 = ADC0-7, not 5 V tolerant)
#define PIN_LADDER 40  // ADC0: R15 4.7 k from +3V3, C7 100 nF
#define PIN_BTN 41     // ADC1: R16 1 M to GND, C8 10 nF
#define PIN_BPM_ENV 42 // ADC2: BPM detector output, around 1.65 V
#define ADC_IN_LADDER 0
#define ADC_IN_BTN 1
#define ADC_IN_BPM 2

// ---- knobs (ADR-015): RV1-RV3 50 k linear from +3V3 (clockwise) to GND, wiper with 100 nF (C72-C74)
#define PIN_KNOB_LEVEL 43     // ADC3, RV1 LEVEL
#define PIN_KNOB_FEEDBACK 44  // ADC4, RV2 FEEDBACK / DECAY
#define PIN_KNOB_TONE 45      // ADC5, RV3 TONE
#define ADC_IN_KNOB0 3        // knob i on ADC3 + i, in the order above
#define PANEL_KNOBS 3

// ---- audio format (ES8388 USB mode: MCLK 12 MHz, fs = MCLK / 250)
#define AUDIO_FS 48000
#define AUDIO_BLOCK 32  // frames per DMA block: 0.67 ms

#endif
