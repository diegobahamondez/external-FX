// ES8388 codec driver (Everest Semiconductor datasheet rev 5.0, July 2018: docs/reference/ES8388_C365736.pdf).

#ifndef ES8388_H
#define ES8388_H

#include <stdbool.h>
#include <stdint.h>

// Needs MCLK running. Configures: I2S master, USB mode (MCLK 12 MHz, fs 48 kHz = MCLK / 250, BCLK = MCLK / 5),
// 16-bit I2S, LIN1 / RIN1 at 0 dB PGA -> ADC, DAC -> LOUT1 / ROUT1 at 0 dB. Returns false if the codec does not
// answer or a register does not read back.
bool es8388_init(void);

// soft mute of the DAC outputs (the codec ramps)
void es8388_mute(bool mute);

bool es8388_read(uint8_t reg, uint8_t *val);
bool es8388_write(uint8_t reg, uint8_t val);

#endif
