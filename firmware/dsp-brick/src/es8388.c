// ES8388 codec driver. Register numbers are decimal, as in the datasheet (rev 5.0) section 6.
//
// Board facts (docs/stack-interface.md 6): CE low -> I2C address 0x10 on the RP2040's I2C1; MCLK 12 MHz from the
// RP2040's GPOUT0 (its crystal); one LRCK pin shared by ADC and DAC; inputs LIN1 / RIN1 (codec feed x 0.40, so
// the 1 V rms full scale is reached at +10 dBu), outputs LOUT1 / ROUT1 into the wet summer. LIN2 / RIN2 / LOUT2 /
// ROUT2 are not connected.

#include "es8388.h"

#include <stdio.h>

#include "board.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "pico/time.h"

enum {
    REG_CONTROL1 = 0,    // SCPReset, LRCM, DACMCLK, SameFs, SeqEn, EnRef, VMIDSEL
    REG_CONTROL2 = 1,    // analog power / low-power bits
    REG_CHIPPOWER = 2,   // digital resets, DLLs, references
    REG_ADCPOWER = 3,
    REG_DACPOWER = 4,
    REG_MASTERMODE = 8,  // MSC, MCLKDIV2, BCLK_INV, BCLKDIV
    REG_ADCCONTROL1 = 9,   // PGA gain
    REG_ADCCONTROL2 = 10,  // input select
    REG_ADCCONTROL3 = 11,
    REG_ADCCONTROL4 = 12,  // ADC data format
    REG_ADCCONTROL5 = 13,  // ADC MCLK / fs ratio
    REG_LADCVOL = 16,
    REG_RADCVOL = 17,
    REG_DACCONTROL1 = 23,  // DAC data format
    REG_DACCONTROL2 = 24,  // DAC MCLK / fs ratio
    REG_DACCONTROL3 = 25,  // ramp, mute
    REG_LDACVOL = 26,
    REG_RDACVOL = 27,
    REG_DACCONTROL16 = 38,  // mixer input select
    REG_DACCONTROL17 = 39,  // left DAC -> left mixer
    REG_DACCONTROL20 = 42,  // right DAC -> right mixer
    REG_DACCONTROL21 = 43,  // shared LRCK
    REG_DACCONTROL23 = 45,  // VROI
    REG_LOUT1VOL = 46,
    REG_ROUT1VOL = 47,
    REG_LOUT2VOL = 48,
    REG_ROUT2VOL = 49,
};

// values (datasheet section 6)
#define MASTER_BCLK_MCLK_DIV5 0x94  // MSC = 1 (master), BCLKDIV = 10100 (MCLK / 5): 2.4 MHz, 50 BCLK per frame
#define FS_RATIO_250 0x12           // single speed, MCLK / 250 = 48 kHz at 12 MHz (USB mode, table 2)
#define FORMAT_I2S_16BIT_ADC 0x0C   // ADCWL = 011 (16-bit), ADCFORMAT = 00 (I2S)
#define FORMAT_I2S_16BIT_DAC 0x18   // DACWL = 011 (16-bit), DACFORMAT = 00 (I2S)
#define OUT_VOL_0DB 0x1E            // LOUT1VOL / ROUT1VOL 011110 = 0 dB
#define DAC_SOFTRAMP 0x20           // DACSoftRamp = 1, ramp 0.5 dB per 4 LRCK
#define DAC_MUTE 0x04

bool es8388_write(uint8_t reg, uint8_t val) {
    uint8_t buf[2] = {reg, val};
    return i2c_write_blocking(CODEC_I2C, CODEC_I2C_ADDR, buf, 2, false) == 2;
}

bool es8388_read(uint8_t reg, uint8_t *val) {
    if (i2c_write_blocking(CODEC_I2C, CODEC_I2C_ADDR, &reg, 1, true) != 1) {
        return false;
    }
    return i2c_read_blocking(CODEC_I2C, CODEC_I2C_ADDR, val, 1, false) == 1;
}

typedef struct {
    uint8_t reg;
    uint8_t val;
} reg_write_t;

static bool write_list(const reg_write_t *list, int n) {
    for (int i = 0; i < n; i++) {
        if (!es8388_write(list[i].reg, list[i].val)) {
            printf("es8388: write reg %u failed\n", list[i].reg);
            return false;
        }
    }
    return true;
}

bool es8388_init(void) {
    i2c_init(CODEC_I2C, CODEC_I2C_HZ);
    gpio_set_function(PIN_CODEC_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_CODEC_SCL, GPIO_FUNC_I2C);  // 2.2k pull-ups on the board

    uint8_t probe;
    if (!es8388_read(REG_CONTROL1, &probe)) {
        printf("es8388: no answer at 0x%02x\n", CODEC_I2C_ADDR);
        return false;
    }

    // reset the control registers to their defaults
    if (!es8388_write(REG_CONTROL1, 0x80) || !es8388_write(REG_CONTROL1, 0x06)) {
        return false;
    }

    static const reg_write_t setup[] = {
        {REG_DACCONTROL3, DAC_MUTE},        // muted while configuring
        {REG_CONTROL2, 0x40},               // analog normal power (bit 6 reserved, kept at its default)
        {REG_CHIPPOWER, 0x00},              // references, DLLs and digital blocks on
        {REG_MASTERMODE, MASTER_BCLK_MCLK_DIV5},
        {REG_DACPOWER, 0xC0},               // DACs and outputs off while configuring
        {REG_CONTROL1, 0x16},               // SameFs, EnRef, VMID 500k divider (default)
        // ---- ADC
        {REG_ADCPOWER, 0xFF},               // ADC powered down while configuring
        {REG_ADCCONTROL1, 0x00},            // PGA 0 dB (line level)
        {REG_ADCCONTROL2, 0x00},            // LINPUT1 / RINPUT1
        {REG_ADCCONTROL3, 0x02},            // stereo (default)
        {REG_ADCCONTROL4, FORMAT_I2S_16BIT_ADC},
        {REG_ADCCONTROL5, FS_RATIO_250},
        {REG_LADCVOL, 0x00},                // 0 dB
        {REG_RADCVOL, 0x00},
        // ADC high-pass filter (register 14) left on: removes DC before the effects
        // ---- DAC
        {REG_DACCONTROL1, FORMAT_I2S_16BIT_DAC},
        {REG_DACCONTROL2, FS_RATIO_250},
        {REG_LDACVOL, 0x00},                // 0 dB
        {REG_RDACVOL, 0x00},
        {REG_DACCONTROL16, 0x00},
        {REG_DACCONTROL17, 0x90},           // left DAC -> left mixer; LIN bypass off
        {REG_DACCONTROL20, 0x90},           // right DAC -> right mixer; RIN bypass off
        {REG_DACCONTROL21, 0x80},           // one LRCK for ADC and DAC (the board has a single LRCK pin)
        {REG_DACCONTROL23, 0x00},           // 1.5k VREF to output
        {REG_LOUT1VOL, OUT_VOL_0DB},
        {REG_ROUT1VOL, OUT_VOL_0DB},
        {REG_LOUT2VOL, 0x00},               // unused outputs at -45 dB and powered off below
        {REG_ROUT2VOL, 0x00},
        // ---- power up
        {REG_ADCPOWER, 0x08},               // inputs and ADCs on, mic bias off
        {REG_DACPOWER, 0x30},               // DACs on, LOUT1 / ROUT1 on, LOUT2 / ROUT2 off
        {REG_CHIPPOWER, 0xF0},              // reset the ADC / DAC state machines ...
        {REG_CHIPPOWER, 0x00},              // ... and start them
    };
    if (!write_list(setup, (int)(sizeof(setup) / sizeof(setup[0])))) {
        return false;
    }

    // read back the clocking registers: catches a codec at the wrong address or a bus fault
    static const reg_write_t verify[] = {
        {REG_MASTERMODE, MASTER_BCLK_MCLK_DIV5},
        {REG_ADCCONTROL5, FS_RATIO_250},
        {REG_DACCONTROL2, FS_RATIO_250},
        {REG_ADCCONTROL4, FORMAT_I2S_16BIT_ADC},
        {REG_DACCONTROL1, FORMAT_I2S_16BIT_DAC},
    };
    for (unsigned i = 0; i < sizeof(verify) / sizeof(verify[0]); i++) {
        uint8_t v = 0;
        if (!es8388_read(verify[i].reg, &v) || v != verify[i].val) {
            printf("es8388: reg %u reads 0x%02x, expected 0x%02x\n", verify[i].reg, v, verify[i].val);
            return false;
        }
    }

    sleep_ms(50);  // VMID / references settle before the outputs are unmuted
    es8388_mute(false);
    return true;
}

void es8388_mute(bool mute) {
    es8388_write(REG_DACCONTROL3, DAC_SOFTRAMP | (mute ? DAC_MUTE : 0));
}
