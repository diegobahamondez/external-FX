// =============================================================================
//  display.cpp
// =============================================================================
//  Serial: one line whenever the shown value changes.
//  TM1637: bit-banged on D8 (CLK) / D12 (DIO), open-drain style (the module or
//  the control board has the pull-ups), 4 digits, no colon.
// =============================================================================
#include "display.h"
#include "config.h"
#include "divisions.h"

static float    shownBpm = -1;
static uint32_t divUntil = 0;
static bool     showingDiv = false;

#if USE_TM1637
static const uint8_t SEG_DP = 0x80;

static uint8_t segFor(char c) {
    switch (c) {
        case '0': return 0x3F; case '1': return 0x06; case '2': return 0x5B; case '3': return 0x4F;
        case '4': return 0x66; case '5': return 0x6D; case '6': return 0x7D; case '7': return 0x07;
        case '8': return 0x7F; case '9': return 0x6F;
        case 'E': return 0x79; case 'd': return 0x5E; case 't': return 0x78; case '-': return 0x40;
        default:  return 0x00;
    }
}

static void tmDelay() { delayMicroseconds(5); }
static void clkHigh() { pinMode(PIN_TM1637_CLK, INPUT); }
static void clkLow()  { pinMode(PIN_TM1637_CLK, OUTPUT); digitalWrite(PIN_TM1637_CLK, LOW); }
static void dioHigh() { pinMode(PIN_TM1637_DIO, INPUT); }
static void dioLow()  { pinMode(PIN_TM1637_DIO, OUTPUT); digitalWrite(PIN_TM1637_DIO, LOW); }

static void tmStart() { dioHigh(); clkHigh(); tmDelay(); dioLow(); tmDelay(); clkLow(); }
static void tmStop()  { clkLow(); dioLow(); tmDelay(); clkHigh(); tmDelay(); dioHigh(); tmDelay(); }
static void tmByte(uint8_t b) {
    for (uint8_t i = 0; i < 8; i++) {
        clkLow();
        if (b & 0x01) { dioHigh(); } else { dioLow(); }
        tmDelay();
        clkHigh();
        tmDelay();
        b >>= 1;
    }
    clkLow(); dioHigh(); tmDelay(); clkHigh(); tmDelay(); clkLow();   // ACK clock
}
static void tmShow(const uint8_t seg[4]) {
    tmStart(); tmByte(0x40); tmStop();                 // auto-increment
    tmStart(); tmByte(0xC0);
    for (uint8_t i = 0; i < 4; i++) { tmByte(seg[i]); }
    tmStop();
    tmStart(); tmByte(0x88 | 0x04); tmStop();          // display on, brightness 4/7
}
static void tmText(const char *text) {                 // up to 4 characters, '.' adds the point
    uint8_t seg[4] = {0, 0, 0, 0};
    uint8_t pos = 0;
    for (const char *p = text; *p && pos <= 4; p++) {
        if (*p == '.' && pos > 0) { seg[pos - 1] |= SEG_DP; continue; }
        if (pos < 4) { seg[pos] = segFor(*p); }
        pos++;
    }
    tmShow(seg);
}
#endif

void displayBegin() {
#if USE_TM1637
    clkHigh();
    dioHigh();
    tmText("----");
#endif
}

static void showBpmNow(float bpm) {
    shownBpm = bpm;
    Serial.print(F("BPM "));
    Serial.println(bpm, 1);
#if USE_TM1637
    char buf[6];
    snprintf(buf, sizeof(buf), "%4d", (int)lround(bpm));
    tmText(buf);
#endif
}

void displayBpm(float bpm) {
    if (showingDiv) {
        shownBpm = -bpm;           // remember, show after the division timeout
        return;
    }
    if (fabs(bpm - shownBpm) >= 0.05) {
        showBpmNow(bpm);
    }
}

void displayDivision(char effect, uint8_t index) {
    Serial.print(effect == 'E' ? F("ECHO div ") : F("DELAY div "));
    Serial.println(DIVISIONS[index].name);
#if USE_TM1637
    char buf[6];
    buf[0] = effect;
    strncpy(buf + 1, DIVISIONS[index].seg, 4);
    buf[5] = 0;
    tmText(buf);
#endif
    if (!showingDiv && shownBpm > 0) {
        shownBpm = -shownBpm;
    }
    showingDiv = true;
    divUntil = millis() + DIV_SHOW_MS;
}

void displayService() {
    if (showingDiv && (int32_t)(millis() - divUntil) >= 0) {
        showingDiv = false;
        if (shownBpm < 0) {
            showBpmNow(-shownBpm);
        }
    }
}
