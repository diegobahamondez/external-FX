// =============================================================================
//  delay_time.cpp
// =============================================================================
#include "delay_time.h"
#include "config.h"

static float msPerKohm = PT_MS_PER_KOHM_DEFAULT;
static float msOffset  = PT_MS_OFFSET_DEFAULT;
static bool  engaged   = false;
static float lastMs    = 0;
static uint16_t lastCode = 0;

// resistance on PT2399 pin 6 <-> delay
static float msFromOhms(float ohms) {
    return msPerKohm * ohms / 1000.0 + msOffset;
}
static float ohmsFromMs(float ms) {
    return (ms - msOffset) / msPerKohm * 1000.0;
}

#if DELAY_DIGIPOT_CHAIN
// ------------------------- MCP4151 chain -------------------------------------
#include <SPI.h>
static float rab = DP_RAB_DEFAULT;
static const uint8_t ADDR_WIPER0 = 0x00;
static const uint8_t ADDR_TCON   = 0x04;
static const uint16_t TCON_ALL_ON     = 0x1FF;   // R0HW R0A R0W R0B connected
static const uint16_t TCON_WIPER_OPEN = 0x1FD;   // R0W = 0: wiper open, chain broken

// 16-bit command: AD3..AD0, C1 C0 = 00 (write), D9..D0. All chips share CS.
// D9 is the slot where each MCP4151 drives CMDERR (high = OK) onto its shared
// SDI/SDO pin: the host sends a 1 there too, so nothing fights (R10-R13 limit it anyway).
static void dpWrite(uint8_t address, uint16_t data) {
    uint16_t command = ((uint16_t)address << 12) | 0x0200 | (data & 0x01FF);
    SPI.beginTransaction(SPISettings(1000000, MSBFIRST, SPI_MODE0));
    digitalWrite(PIN_DP_CS, LOW);
    SPI.transfer16(command);
    digitalWrite(PIN_DP_CS, HIGH);
    SPI.endTransaction();
}

static float chainOhms(uint16_t code) {
    return DP_SERIES_OHM + DP_COUNT * (rab * code / 256.0 + DP_RW_OHM);
}

void delayBegin() {
    pinMode(PIN_DP_CS, OUTPUT);
    digitalWrite(PIN_DP_CS, HIGH);
    SPI.begin();
    delayEngage(false);
}

void delayEngage(bool on) {
    engaged = on;
    dpWrite(ADDR_TCON, on ? TCON_ALL_ON : TCON_WIPER_OPEN);
}

void delaySetRaw(uint16_t code) {
    lastCode = min(code, (uint16_t)256);
    dpWrite(ADDR_WIPER0, lastCode);
    lastMs = msFromOhms(chainOhms(lastCode));
}

float delayMinMs() { return msFromOhms(chainOhms(0)); }
float delayMaxMs() { return msFromOhms(chainOhms(256)); }

float delaySetMs(float ms) {
    float perChip = (ohmsFromMs(ms) - DP_SERIES_OHM) / DP_COUNT - DP_RW_OHM;
    long code = lround(perChip / rab * 256.0);
    delaySetRaw((uint16_t)constrain(code, 0L, 256L));
    return lastMs;
}

void delaySetRab(float ohms) { rab = ohms; }

#else
// ------------------------- echo shield: MCP4725 + current sink --------------
//  I = Vdac * 10/32 / 2k pulled out of pin 6; the PT2399 behaves as if
//  R = Vpin6 / I were on pin 6. Open loop: Vpin6 is only "about 2.5 V".
#include <Wire.h>
static float dacVolts(uint16_t code) { return 5.0 * code / 4095.0; }

static void dacWrite(uint16_t code) {
    Wire.beginTransmission(ECHO_DAC_ADDR);
    Wire.write((uint8_t)((code >> 8) & 0x0F));   // fast write, normal power
    Wire.write((uint8_t)(code & 0xFF));
    Wire.endTransmission();
}

static float ohmsFromCode(uint16_t code) {
    float amps = dacVolts(code) * SINK_DIVIDER / SINK_EMITTER_R;
    return amps > 1e-7 ? PT_PIN6_VOLTS / amps : 1e9;
}

void delayBegin() {
    Wire.begin();
    pinMode(PIN_SYNC_OFF, OUTPUT);
    delayEngage(false);
}

void delayEngage(bool on) { engaged = on; }      // D4 itself switches the echo board

void delaySetRaw(uint16_t code) {
    lastCode = min(code, (uint16_t)4095);
    dacWrite(lastCode);
    lastMs = msFromOhms(ohmsFromCode(lastCode));
}

float delayMinMs() { return msFromOhms(ohmsFromCode(4095)); }
float delayMaxMs() { return 600.0; }              // PT2399 gets noisy beyond this

float delaySetMs(float ms) {
    ms = constrain(ms, delayMinMs(), delayMaxMs());
    float amps = PT_PIN6_VOLTS / ohmsFromMs(ms);
    long code = lround(amps * SINK_EMITTER_R / SINK_DIVIDER / 5.0 * 4095.0);
    delaySetRaw((uint16_t)constrain(code, 1L, 4095L));
    return lastMs;
}

void delaySetRab(float) {}
#endif

void delaySetCalibration(float a, float b) {
    msPerKohm = a;
    msOffset = b;
}

void delayPrintStatus(Stream &out) {
    out.print(F("delay: "));
    out.print(engaged ? F("Arduino") : F("TIME pot"));
    out.print(F("  code "));
    out.print(lastCode);
    out.print(F("  ~"));
    out.print(lastMs, 0);
    out.print(F(" ms  range "));
    out.print(delayMinMs(), 0);
    out.print(F("..."));
    out.print(delayMaxMs(), 0);
    out.print(F(" ms  cal "));
    out.print(msPerKohm, 2);
    out.print(F(" ms/k + "));
    out.print(msOffset, 1);
#if DELAY_DIGIPOT_CHAIN
    out.print(F("  Rab "));
    out.print(rab, 0);
#endif
    out.println();
}
