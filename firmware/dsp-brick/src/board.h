// DSP brick (reverb PCB rev 0.2): pins and fixed hardware facts.
// Source: kicad/reverb/reverb.kicad_sch (netlist kicad/reverb/reverb.net, checked 16 Dec 2026) and
// docs/stack-interface.md section 6. Change the schematic first, then this file.

#ifndef BOARD_H
#define BOARD_H

// ---- debug header J3: GND, SWCLK, SWDIO, UART TX
#define PIN_UART_TX 0

// ---- codec control: ES8388 on I2C1, 2.2k pull-ups to +3V3 (R28 / R29), CE low -> address 0x10
#define CODEC_I2C i2c1
#define PIN_CODEC_SDA 2
#define PIN_CODEC_SCL 3
#define CODEC_I2C_ADDR 0x10
#define CODEC_I2C_HZ 100000

// ---- stack bus: I2C0 slave through BSS138 level shifters Q1 / Q2 (10k pull-ups on this side, 4.7k to 5 V on the
//      control brick). 100 kHz (stack-interface 2).
#define STACK_I2C i2c0
#define PIN_STACK_SDA 4
#define PIN_STACK_SCL 5
#define STACK_I2C_DEFAULT_ADDR 0x30

// ---- own SEL1 from J1.22 through R50 10k / R51 15k (5 V -> 3.0 V). Pulled down: low when nothing drives it.
#define PIN_SEL1 6

// ---- I2S: the codec is the master (BCLK, LRCK are inputs here)
#define PIN_I2S_BCLK 18
#define PIN_I2S_LRCK 19
#define PIN_I2S_DSDIN 20   // to the codec (DAC data)
#define PIN_I2S_MCLK 21    // GPOUT0: 12 MHz crystal clock to the codec
#define PIN_I2S_ASDOUT 22  // from the codec (ADC data)

// ---- panel
#define PIN_LED 25        // red 0805 through 1k, active high
#define PIN_DIV_MINUS 12  // SW1 to GND, internal pull-up
#define PIN_DIV_PLUS 13   // SW2 to GND, internal pull-up
#define PIN_POT_LEVEL 26  // ADC0, knob 1 (16, 73.5)
#define PIN_POT_TONE 27   // ADC1, knob 2 (43, 73.5)
#define PIN_POT_DECAY 28  // ADC2, knob 3 (16, 45.5)
#define PIN_POT_4 29      // ADC3, knob 4 (43, 45.5)
#define POT_ADC_FIRST 0   // ADC input of PIN_POT_LEVEL; the four pots are ADC0..ADC3 in knob order

// ---- audio format (ES8388 USB mode: MCLK 12 MHz, fs = MCLK / 250)
#define AUDIO_FS 48000
#define AUDIO_BLOCK 32  // frames per DMA block: 0.67 ms, about 1.4 ms of buffering added to the codec's latency

#endif
