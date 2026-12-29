// =============================================================================
//  echo_v1_uno.ino  -  tap tempo + note division sync for the echo v1 board
// =============================================================================
//  Board:  Arduino UNO R3 (ATmega328P) or Arduino Mega 2560, wired to the
//          echo v1 shield (kicad/echo, ordered 11 Dec 2026) with jumper wires.
//          The board is detected from the one selected in the Arduino IDE.
//
//  What it does
//    - TAP (D2): tap the tempo. 2 taps start the sync, more taps refine it
//      (average of the last 4 intervals; a gap over 2 s starts a new sequence).
//    - DIV- (D8) / DIV+ (D9): shorter / longer note division.
//    - Hold DIV- and DIV+ together for 1 s: sync off (TIME knob sets the delay)
//      or back on.
//    - The delay is CLOSED LOOP: the sketch counts the PT2399 clock (/16) on D5
//      (Mega: D47) with a hardware timer and trims the DAC until the measured delay matches the tempo.
//      Needs solder jumper JP1 bridged. Without it the sketch runs open loop
//      (roughly right, not in time) and says so on Serial.
//    - LED on D13 blinks on the beat while synced.
//    - TM1637 4-digit display (optional): BPM with one decimal ('140.7'),
//      the point after the last digit blinking on the beat. Needs a module
//      with decimal points (a clock module with only a colon shows '1407');
//      the beat fraction for 1.2 s after a DIV press, as rekordbox counts them
//      (1:8 = 1/8 beat, 1:4, 1:2, 3:4, 1:1 = 1 beat, 2:1 = 2 beats); on the TIME knob 't350' = measured
//      delay in ms ('----' without the clock); 'Err' = echo DAC not answering.
//    - Serial monitor at 115200 baud shows tempo, division and measured delay.
//
//  Wiring (echo board header pad -> Arduino pin)
//    echo pad   UNO    Mega 2560
//    VIN        VIN    VIN        the echo board's 12 V also powers the Arduino
//    GND        GND    GND
//    A4 (SDA)   A4     D20 SDA    I2C to the echo DAC (MCP4725, 0x62). On the echo
//    A5 (SCL)   A5     D21 SCL    board use the A4 / A5 pads: its SDA/SCL pads by AREF are not connected
//    D2         D2     D2         TAP (echo board has the 10 k pull-up)
//    D4         D4     D4         SYNC_OFF: LOW = Arduino sets the delay
//    D5         D5     D47        delay clock /16 (bridge JP1!) - keep this wire short
//    D6         D6     D6         CLK_OFF: LOW = clock divider runs
//    Buttons (momentary, to GND):  TAP on D2, DIV- on D8, DIV+ on D9 (both boards)
//    TM1637 module:  CLK -> D10, DIO -> D11, VCC -> Arduino 5V, GND -> GND
//    Do NOT connect the Arduino's 5V pin to the echo board (it makes its own +5V).
//
//  Echo board facts used here (echo.kicad_sch, netlist checked 21 Dec 2026)
//    MCP4725 (Vref = +5V) -> 22k/10k divider -> MCP6001 + MMBT3904 sink, 2k emitter
//    resistor (R41), 1M (R48) from +5V into the emitter: the sink current pulled
//    from PT2399 pin 6 is  I = V+/2k - (5 V - V+)/1M,  V+ = Vdac * 10/32.
//    PT2399 delay = 683 / f_CLK(MHz) ms. D5 sees f_CLK / 16 (74HC4040 Q3, pin 5).
// =============================================================================

#include <Wire.h>

// ---- Pins ----------------------------------------------------------------------
static const uint8_t PIN_TAP      = 2;
static const uint8_t PIN_SYNC_OFF = 4;
#if defined(__AVR_ATmega2560__)
static const uint8_t PIN_CLK_IN   = 47;   // Timer5 external clock input T5 (PL2)
#elif defined(__AVR_ATmega328P__)
static const uint8_t PIN_CLK_IN   = 5;    // Timer1 external clock input T1 (PD5)
#else
#error "Select Arduino Uno or Arduino Mega 2560"
#endif
static const uint8_t PIN_CLK_OFF  = 6;
static const uint8_t PIN_DIV_DOWN = 8;
static const uint8_t PIN_DIV_UP   = 9;
static const uint8_t PIN_LED      = LED_BUILTIN;   // D13
static const uint8_t PIN_TM_CLK   = 10;   // TM1637 display
static const uint8_t PIN_TM_DIO   = 11;

// ---- Echo board ----------------------------------------------------------------
static const uint8_t DAC_ADDR        = 0x62;
static const float   DAC_VREF        = 5.0;
static const float   SINK_DIVIDER    = 10.0 / 32.0;
static const float   SINK_EMITTER_R  = 2000.0;
static const float   SINK_BLEED_R    = 1.0e6;
static const float   PT_MS_TIMES_MHZ = 683.0;   // delay_ms * f_CLK_MHz
static const float   CLK_DIVIDER     = 16.0;    // f_D5 = f_CLK / 16

// Open-loop model of the PT2399 (only the starting point and the JP1-open
// fallback): delay = PT_MS_PER_KOHM * R + PT_MS_OFFSET, R = Vpin6 / I.
static const float PT_MS_PER_KOHM = 11.46;
static const float PT_MS_OFFSET   = 29.7;
static const float PT_PIN6_VOLTS  = 2.5;

// ---- Range and tempo -----------------------------------------------------------
static const float    DELAY_MIN_MS   = 35.0;    // PT2399's own limit; the sink's real floor
                                                // (about 66 ms estimated) is measured and learned
static const float    DELAY_MAX_MS   = 1000.0;  // PT2399 gets grainier above ~600 ms; 600 = cleaner
static const float    BPM_MIN        = 40.0;
static const float    BPM_MAX        = 240.0;
static const uint32_t TAP_TIMEOUT_US = 2000000UL;
static const uint8_t  TAP_AVERAGE    = 4;
static const uint16_t TAP_REARM_MS   = 30;
static const uint16_t DEBOUNCE_MS    = 20;
static const uint16_t BOTH_HOLD_MS   = 1000;
static const uint16_t BEAT_LED_MS    = 60;

// ---- Closed loop ---------------------------------------------------------------
static const uint16_t GATE_MS        = 100;     // counting window
static const float    LOCK_TOLERANCE = 0.004;   // +-0.4 %: no correction inside this,
                                                // widened to 0.6 DAC steps at long delays
static const float    MAX_STEP_RATIO = 1.5;     // largest current change per step
static const float    CLK_D5_MIN_HZ  = 20000.0; // outside this: no valid clock on D5
static const float    CLK_D5_MAX_HZ  = 2000000.0;

// ---- Beat fractions, shortest first (length = num/den beats) ---------------
struct Division {
    const char *name;
    const char *disp;   // TM1637 text, ':' = the colon
    uint8_t num;
    uint8_t den;
};

static const Division DIVISIONS[] = {   // beat fractions, as rekordbox / Pioneer
    {"1/8 beat", " 1:8", 1, 8},   // plays only if this board reaches it, else as 1/4 beat
    {"1/4 beat", " 1:4", 1, 4},
    {"1/2 beat", " 1:2", 1, 2},
    {"3/4 beat", " 3:4", 3, 4},
    {"1 beat",   " 1:1", 1, 1},
    {"2 beats",  " 2:1", 2, 1},
};
static const uint8_t DIVISION_COUNT   = sizeof(DIVISIONS) / sizeof(DIVISIONS[0]);
static const uint8_t DIVISION_DEFAULT = 2;   // 1/2 beat

// Debounced push button (declared up here: the Arduino IDE puts its function
// prototypes before the first function, and they use this type)
struct Button {
    uint8_t  pin;
    bool     stable;      // true = pressed
    bool     lastRaw;
    uint32_t changedMs;
};

// =============================================================================
//  State
// =============================================================================
static bool     syncOn       = false;
static bool     haveTempo    = false;
static float    bpm          = 120.0;
static uint8_t  division     = DIVISION_DEFAULT;
static float    targetMs     = 0;
static uint16_t dacCode      = 0;
static bool     dacOk        = false;
static bool     clockValid   = false;
static bool     locked       = false;
static float    measuredMs   = 0;
static bool     sinkMeasured = false;
static float    learnedMinMs = DELAY_MIN_MS;   // raised if this PT2399 cannot go that short   // measuredMs was taken with the sink in control
static uint32_t beatPeriodUs = 500000UL;
static uint32_t beatOriginUs = 0;

// =============================================================================
//  TM1637 display (bit-banged, open drain: the lines are only pulled low or
//  released to the pull-ups, the module's and the Arduino's own)
// =============================================================================
static const uint8_t  TM_BRIGHTNESS = 4;      // 0..7
static const uint16_t MESSAGE_MS    = 1200;
static const uint8_t  SEG_COLON     = 0x80;   // digit 2: colon (or its point on dot modules)
static const uint8_t  SEG_POINT     = 0x80;   // any digit: its decimal point (dot modules)

static uint8_t  shownSeg[4]   = {0xFF, 0xFF, 0xFF, 0xFF};
static uint8_t  messageSeg[4] = {0, 0, 0, 0};
static bool     messageActive = false;
static uint32_t messageUntilMs = 0;
static bool     tmAck         = true;    // every byte of the last write was acknowledged
static bool     tmAnswering   = false;
static bool     tmReported    = false;
static uint32_t tmLastTryMs   = 0;

static uint8_t segFor(char c) {
    switch (c) {
        case '0': return 0x3F;
        case '1': return 0x06;
        case '2': return 0x5B;
        case '3': return 0x4F;
        case '4': return 0x66;
        case '5': return 0x6D;
        case '6': return 0x7D;
        case '7': return 0x07;
        case '8': return 0x7F;
        case '9': return 0x6F;
        case 'A': return 0x77;
        case 'E': return 0x79;
        case 'F': return 0x71;
        case 'O': return 0x3F;
        case 'P': return 0x73;
        case 'd': return 0x5E;
        case 'n': return 0x54;
        case 'r': return 0x50;
        case 't': return 0x78;
        case '-': return 0x40;
        case '_': return 0x08;
        default:  return 0x00;
    }
}

// Up to 4 digits; a ':' lights the colon after the digit before it
// (the colon sits between digits 2 and 3, so ':' belongs in 3rd place);
// a '.' lights the decimal point of the digit before it.
static void textToSeg(const char *text, uint8_t seg[4]) {
    uint8_t pos = 0;
    for (uint8_t i = 0; i < 4; i++) {
        seg[i] = 0;
    }
    for (const char *c = text; *c; c++) {
        if (*c == ':') {
            if (pos > 0) {
                seg[pos - 1] |= SEG_COLON;
            }
        } else if (*c == '.') {
            if (pos > 0) {
                seg[pos - 1] |= SEG_POINT;
            }
        } else if (pos < 4) {
            seg[pos++] = segFor(*c);
        }
    }
}

// 100 us per step, as the common TM1637Display library: many modules have
// capacitors on CLK / DIO that slow the edges down.
static const uint8_t TM_BIT_US = 100;

static void tmWait() {
    delayMicroseconds(TM_BIT_US);
}

static void tmLow(uint8_t pin) {
    digitalWrite(pin, LOW);   // pull-up off first, then drive low
    pinMode(pin, OUTPUT);
}

static void tmRelease(uint8_t pin) {
    pinMode(pin, INPUT_PULLUP);
}

static void tmStart() {
    tmRelease(PIN_TM_DIO);
    tmRelease(PIN_TM_CLK);
    tmWait();
    tmLow(PIN_TM_DIO);
    tmWait();
    tmLow(PIN_TM_CLK);
}

static void tmStop() {
    tmLow(PIN_TM_CLK);
    tmLow(PIN_TM_DIO);
    tmWait();
    tmRelease(PIN_TM_CLK);
    tmWait();
    tmRelease(PIN_TM_DIO);
    tmWait();
}

static void tmByte(uint8_t value) {
    for (uint8_t bit = 0; bit < 8; bit++) {   // LSB first
        tmLow(PIN_TM_CLK);
        if (value & 0x01) {
            tmRelease(PIN_TM_DIO);
        } else {
            tmLow(PIN_TM_DIO);
        }
        tmWait();
        tmRelease(PIN_TM_CLK);
        tmWait();
        value >>= 1;
    }
    // ACK clock: the TM1637 pulls DIO low after the 8th bit if it is there.
    // Read it with CLK high, then hold DIO low ourselves before CLK falls
    // (same sequence as the TM1637Display library).
    tmLow(PIN_TM_CLK);
    tmWait();
    tmRelease(PIN_TM_DIO);
    tmWait();
    tmRelease(PIN_TM_CLK);
    tmWait();
    if (digitalRead(PIN_TM_DIO) == LOW) {
        tmLow(PIN_TM_DIO);
    } else {
        tmAck = false;
    }
    tmWait();
    tmLow(PIN_TM_CLK);
    tmWait();
}

static bool tmShow(const uint8_t seg[4]) {
    tmAck = true;
    tmStart();
    tmByte(0x40);   // data command: write, auto increment
    tmStop();
    tmStart();
    tmByte(0xC0);   // address 0
    for (uint8_t i = 0; i < 4; i++) {
        tmByte(seg[i]);
    }
    tmStop();
    tmStart();
    tmByte(0x88 | TM_BRIGHTNESS);   // display on
    tmStop();
    return tmAck;
}

static void tmReport(bool answering) {
    if (tmReported && answering == tmAnswering) {
        return;
    }
    tmReported = true;
    tmAnswering = answering;
    if (answering) {
        Serial.println(F("Display: TM1637 answering on D10 (CLK) / D11 (DIO)"));
    } else {
        Serial.println(F("Display: NO answer on D10 (CLK) / D11 (DIO). Check VCC = 5 V, GND, "
                         "CLK and DIO not swapped, and that it is a 4-pin TM1637 module"));
    }
}

static void showMessage(const char *fourChars) {
    textToSeg(fourChars, messageSeg);
    messageActive = true;
    messageUntilMs = millis() + MESSAGE_MS;
}

static void displayBegin() {
    tmRelease(PIN_TM_CLK);
    tmRelease(PIN_TM_DIO);
    uint8_t dashes[4] = {0x40, 0x40, 0x40, 0x40};
    tmReport(tmShow(dashes));
    memcpy(shownSeg, dashes, 4);
    tmLastTryMs = millis();
}

static void displayService() {
    uint8_t seg[4];
    char buf[8];
    if (messageActive && (int32_t)(millis() - messageUntilMs) >= 0) {
        messageActive = false;
    }
    if (messageActive) {
        memcpy(seg, messageSeg, 4);
    } else if (!dacOk) {
        textToSeg("Err ", seg);
    } else if (syncOn) {
        // BPM with one decimal ('140.7', ' 98.5'); the point after the last
        // digit blinks on the beat
        uint32_t phaseUs = (micros() - beatOriginUs) % beatPeriodUs;
        bool onBeat = (phaseUs < 100000UL);
        int tenths = (int)(bpm * 10.0 + 0.5);
        snprintf(buf, sizeof(buf), "%3d.%d%s", tenths / 10, tenths % 10, onBeat ? "." : "");
        textToSeg(buf, seg);
    } else if (clockValid) {
        int ms = (int)(measuredMs + 0.5);
        snprintf(buf, sizeof(buf), "t%3d", ms > 999 ? 999 : ms);
        textToSeg(buf, seg);
    } else {
        textToSeg("----", seg);
    }
    // write on a change; while nothing answers, retry once a second (wiring fixed live)
    bool retry = !tmAnswering && millis() - tmLastTryMs >= 1000;
    if (memcmp(seg, shownSeg, 4) != 0 || retry) {
        tmReport(tmShow(seg));
        memcpy(shownSeg, seg, 4);
        tmLastTryMs = millis();
    }
}

// =============================================================================
//  MCP4725 DAC and the current sink
// =============================================================================
static void dacWrite(uint16_t code) {
    code = min(code, (uint16_t)4095);
    Wire.beginTransmission(DAC_ADDR);
    Wire.write((uint8_t)((code >> 8) & 0x0F));   // fast mode write, normal power
    Wire.write((uint8_t)(code & 0xFF));
    dacOk = (Wire.endTransmission() == 0);
    dacCode = code;
}

static float sinkAmpsFromCode(float code) {
    float vPlus = DAC_VREF * code / 4095.0 * SINK_DIVIDER;
    float amps = vPlus / SINK_EMITTER_R - (5.0 - vPlus) / SINK_BLEED_R;
    return max(amps, 0.0f);
}

static float codeFromSinkAmps(float amps) {
    // inverse of sinkAmpsFromCode
    float vPlus = (amps + 5.0 / SINK_BLEED_R) / (1.0 / SINK_EMITTER_R + 1.0 / SINK_BLEED_R);
    return vPlus / SINK_DIVIDER / DAC_VREF * 4095.0;
}

static uint16_t clampCode(float code) {
    if (code < 1.0) {
        return 1;
    }
    if (code > 4095.0) {
        return 4095;
    }
    return (uint16_t)(code + 0.5);
}

// Open-loop guess of the code for a delay (start point and fallback)
static uint16_t modelCodeForMs(float ms) {
    float kohm = (ms - PT_MS_OFFSET) / PT_MS_PER_KOHM;
    float amps = PT_PIN6_VOLTS / (kohm * 1000.0);
    return clampCode(codeFromSinkAmps(amps));
}

// =============================================================================
//  Clock counter: a 16-bit timer counts rising edges on its T input,
//  overflows in software. UNO: Timer1 / T1 = D5. Mega: Timer5 / T5 = D47.
// =============================================================================
#if defined(__AVR_ATmega2560__)
  #define CNT_TCCRA  TCCR5A
  #define CNT_TCCRB  TCCR5B
  #define CNT_TCNT   TCNT5
  #define CNT_TIFR   TIFR5
  #define CNT_TIMSK  TIMSK5
  #define CNT_TOV    TOV5
  #define CNT_TOIE   TOIE5
  #define CNT_EXT_RISING (_BV(CS52) | _BV(CS51) | _BV(CS50))
  #define CNT_OVF_vect TIMER5_OVF_vect
#else
  #define CNT_TCCRA  TCCR1A
  #define CNT_TCCRB  TCCR1B
  #define CNT_TCNT   TCNT1
  #define CNT_TIFR   TIFR1
  #define CNT_TIMSK  TIMSK1
  #define CNT_TOV    TOV1
  #define CNT_TOIE   TOIE1
  #define CNT_EXT_RISING (_BV(CS12) | _BV(CS11) | _BV(CS10))
  #define CNT_OVF_vect TIMER1_OVF_vect
#endif

static volatile uint16_t counterOverflows = 0;

ISR(CNT_OVF_vect) {
    counterOverflows++;
}

static void counterBegin() {
    pinMode(PIN_CLK_IN, INPUT_PULLUP);   // holds D5 high (no counts) if JP1 is open
    noInterrupts();
    CNT_TCCRA = 0;
    CNT_TCCRB = 0;
    CNT_TCNT = 0;
    CNT_TIFR = _BV(CNT_TOV);
    CNT_TIMSK = _BV(CNT_TOIE);
    CNT_TCCRB = CNT_EXT_RISING;   // external clock on the T pin, rising edge
    interrupts();
}

// Total edge count; safe against an overflow between the two reads
static uint32_t counterRead() {
    noInterrupts();
    uint16_t low = CNT_TCNT;
    uint16_t high = counterOverflows;
    if ((CNT_TIFR & _BV(CNT_TOV)) && low < 0x8000) {
        high++;   // overflow happened but its interrupt has not run yet
    }
    interrupts();
    return ((uint32_t)high << 16) | low;
}

// =============================================================================
//  Delay control
// =============================================================================
static uint32_t gateStartUs     = 0;
static uint32_t gateStartCount  = 0;
static bool     skipNextGate    = true;

static float foldIntoRange(float ms) {
    // keep the echo on the beat grid: halve or double until it fits
    while (ms > DELAY_MAX_MS) {
        ms *= 0.5;
    }
    while (ms < learnedMinMs) {
        ms *= 2.0;
    }
    return ms;
}

static void printStatus() {
    Serial.print(syncOn ? F("SYNC ") : F("TIME knob "));
    Serial.print(bpm, 1);
    Serial.print(F(" BPM  "));
    Serial.print(DIVISIONS[division].name);
    if (syncOn) {
        Serial.print(F("  target "));
        Serial.print(targetMs, 1);
        Serial.print(F(" ms  measured "));
        if (clockValid) {
            Serial.print(measuredMs, 1);
            Serial.print(F(" ms"));
        } else {
            Serial.print(F("-- (no clock: bridge JP1, check the D5 wire; open loop)"));
        }
        Serial.print(F("  DAC "));
        Serial.print(dacCode);
        Serial.print(locked ? F("  LOCKED") : F(""));
    }
    if (!dacOk) {
        Serial.print(F("  [DAC 0x62 not answering: check A4/A5, GND, 12 V]"));
    }
    Serial.println();
}

static void applyTarget() {
    float noteMs = 60000.0 / bpm * DIVISIONS[division].num / DIVISIONS[division].den;
    targetMs = foldIntoRange(noteMs);
    locked = false;
    if (!syncOn) {
        return;
    }
    // jump close with the model (or with the measured clock, if we have one)
    if (clockValid && sinkMeasured) {
        float ratio = constrain(measuredMs / targetMs, 0.25, 4.0);
        float amps = sinkAmpsFromCode(dacCode) * ratio;
        dacWrite(clampCode(codeFromSinkAmps(amps)));
    } else {
        dacWrite(modelCodeForMs(targetMs));
    }
    skipNextGate = true;
    printStatus();
}

static void setSync(bool on) {
    syncOn = on;
    sinkMeasured = false;
    digitalWrite(PIN_SYNC_OFF, on ? LOW : HIGH);   // LOW: the Arduino sets the delay
    showMessage(on ? "  On" : " OFF");
    if (on) {
        applyTarget();
    } else {
        locked = false;
        digitalWrite(PIN_LED, LOW);
        printStatus();
    }
}

static void delayService() {
    uint32_t nowUs = micros();
    if (nowUs - gateStartUs < (uint32_t)GATE_MS * 1000UL) {
        return;
    }
    uint32_t count = counterRead();
    uint32_t edges = count - gateStartCount;
    uint32_t spanUs = nowUs - gateStartUs;
    gateStartUs = nowUs;
    gateStartCount = count;

    if (skipNextGate) {   // the window spanned a DAC change: the VCO was moving
        skipNextGate = false;
        return;
    }

    float fD5 = edges * 1.0e6 / spanUs;
    bool valid = (fD5 > CLK_D5_MIN_HZ && fD5 < CLK_D5_MAX_HZ);
    if (valid != clockValid) {
        clockValid = valid;
        printStatus();
    }
    if (!valid) {
        measuredMs = 0;
        sinkMeasured = false;
        return;
    }
    float fClkMHz = fD5 * CLK_DIVIDER / 1.0e6;
    measuredMs = PT_MS_TIMES_MHZ / fClkMHz;

    sinkMeasured = syncOn;
    if (!syncOn) {
        return;   // TIME knob mode: measure only (handy to check the knob range)
    }

    float error = (measuredMs - targetMs) / targetMs;
    // one DAC step changes the delay by about dI / I: never ask for less than that
    float amps = sinkAmpsFromCode(dacCode);
    float stepRel = amps > 0 ? (sinkAmpsFromCode(dacCode + 1) - amps) / amps : 0;
    float tolerance = max(LOCK_TOLERANCE, 0.6f * stepRel);
    if (fabs(error) <= tolerance) {
        if (!locked) {
            locked = true;
            printStatus();
        }
        return;
    }
    // Delay is about (offset + k / sink current). Scaling the current by the plain
    // delay ratio ignores the offset, so it always under-corrects a little and never
    // overshoots, whatever this chip's real offset is (stable down to the 35 ms end).
    float ratio = measuredMs / targetMs;
    ratio = constrain(ratio, 1.0 / MAX_STEP_RATIO, MAX_STEP_RATIO);
    uint16_t next = clampCode(codeFromSinkAmps(amps * ratio));
    if (next == dacCode) {   // smaller than one DAC step: nudge by one
        next = (error > 0) ? min(dacCode + 1, 4095) : max(dacCode - 1, 1);
    }
    if (next == dacCode) {
        // at the end of the range. Too long at full current: this chip's shortest
        // delay is longer than DELAY_MIN_MS. Learn it and fold the note up.
        if (error > 0 && dacCode == 4095 && measuredMs * 1.02 < DELAY_MAX_MS / 2) {
            learnedMinMs = measuredMs * 1.02;
            Serial.print(F("Shortest delay on this board: "));
            Serial.print(measuredMs, 1);
            Serial.println(F(" ms"));
            applyTarget();
        }
        return;
    }
    locked = false;
    dacWrite(next);
    skipNextGate = true;
}

// =============================================================================
//  DAC presence: re-check once a second while it is not answering
// =============================================================================
static uint32_t lastProbeMs = 0;

static void dacProbeService() {
    if (dacOk || millis() - lastProbeMs < 1000) {
        return;
    }
    lastProbeMs = millis();
    dacWrite(dacCode);   // rewrites the last code; sets dacOk on success
    if (dacOk) {
        printStatus();
    }
}

// =============================================================================
//  Tap tempo (interrupt timestamps the first falling edge; re-armed after release)
// =============================================================================
static volatile bool     tapArmed   = true;
static volatile bool     tapPending = false;
static volatile uint32_t tapEdgeUs  = 0;
static uint32_t tapHighSinceMs = 0;
static uint32_t lastTapUs      = 0;
static bool     haveLastTap    = false;
static uint32_t tapIntervals[TAP_AVERAGE];
static uint8_t  tapCount = 0;
static uint8_t  tapHead  = 0;

static void tapIsr() {
    if (!tapArmed) {
        return;
    }
    tapEdgeUs = micros();
    tapArmed = false;
    tapPending = true;
}

static void tapService() {
    uint32_t nowMs = millis();
    if (digitalRead(PIN_TAP) == HIGH) {
        if (nowMs - tapHighSinceMs >= TAP_REARM_MS) {
            tapArmed = true;
        }
    } else {
        tapHighSinceMs = nowMs;
    }

    noInterrupts();
    bool got = tapPending;
    uint32_t t = tapEdgeUs;
    tapPending = false;
    interrupts();
    if (!got) {
        return;
    }

    beatOriginUs = t;   // every tap puts the beat LED in phase
    if (haveLastTap) {
        uint32_t interval = t - lastTapUs;
        if (interval > TAP_TIMEOUT_US) {
            tapCount = 0;
            tapHead = 0;
        } else {
            if (tapCount > 0) {
                uint32_t sum = 0;
                for (uint8_t i = 0; i < tapCount; i++) {
                    sum += tapIntervals[i];
                }
                uint32_t avg = sum / tapCount;
                if (interval > avg + avg / 3 || interval < avg - avg / 3) {
                    tapCount = 0;   // tempo changed a lot: start averaging again
                    tapHead = 0;
                }
            }
            tapIntervals[tapHead] = interval;
            tapHead = (tapHead + 1) % TAP_AVERAGE;
            if (tapCount < TAP_AVERAGE) {
                tapCount++;
            }
            uint32_t sum = 0;
            for (uint8_t i = 0; i < tapCount; i++) {
                sum += tapIntervals[i];
            }
            float avgUs = (float)sum / tapCount;
            bpm = constrain(60.0e6 / avgUs, BPM_MIN, BPM_MAX);
            beatPeriodUs = (uint32_t)(60.0e6 / bpm);
            haveTempo = true;
            if (syncOn) {
                applyTarget();
            } else {
                setSync(true);   // the first tempo turns the sync on
            }
        }
    }
    lastTapUs = t;
    haveLastTap = true;
}

// =============================================================================
//  DIV buttons
// =============================================================================

static Button divDown = {PIN_DIV_DOWN, false, false, 0};
static Button divUp   = {PIN_DIV_UP,   false, false, 0};
static uint32_t bothSinceMs  = 0;
static bool     bothHandled  = false;
static bool     suppressStep = false;   // after a two-button hold, ignore the releases

// returns true on a debounced press
static bool buttonUpdate(Button &b, uint32_t nowMs, bool &released) {
    released = false;
    bool raw = (digitalRead(b.pin) == LOW);
    if (raw != b.lastRaw) {
        b.lastRaw = raw;
        b.changedMs = nowMs;
    }
    if (raw != b.stable && nowMs - b.changedMs >= DEBOUNCE_MS) {
        b.stable = raw;
        released = !raw;
        return raw;
    }
    return false;
}

static void stepDivision(int8_t step) {
    int8_t next = (int8_t)division + step;
    if (next < 0 || next >= DIVISION_COUNT) {
        return;
    }
    division = (uint8_t)next;
    showMessage(DIVISIONS[division].disp);
    if (syncOn) {
        applyTarget();
    } else {
        printStatus();
    }
}

static void buttonsService() {
    uint32_t nowMs = millis();
    bool downReleased;
    bool upReleased;
    buttonUpdate(divDown, nowMs, downReleased);
    buttonUpdate(divUp, nowMs, upReleased);

    // Both held: sync on/off. Act on the hold, ignore the releases that follow.
    if (divDown.stable && divUp.stable) {
        if (bothSinceMs == 0) {
            bothSinceMs = nowMs;
        }
        suppressStep = true;
        if (!bothHandled && nowMs - bothSinceMs >= BOTH_HOLD_MS) {
            bothHandled = true;
            if (syncOn) {
                setSync(false);
            } else if (haveTempo) {
                setSync(true);
            } else {
                Serial.println(F("Tap a tempo first"));
                showMessage("tAP ");
            }
        }
        return;
    }
    bothSinceMs = 0;
    bothHandled = false;

    // A single press steps on release, so a two-button hold never steps first.
    if (!divDown.stable && !divUp.stable && suppressStep) {
        suppressStep = false;
        return;
    }
    if (suppressStep) {
        return;
    }
    if (downReleased) {
        stepDivision(-1);
    }
    if (upReleased) {
        stepDivision(+1);
    }
}

// =============================================================================
//  Beat LED
// =============================================================================
static void ledService() {
    if (!syncOn) {
        return;
    }
    uint32_t phaseUs = (micros() - beatOriginUs) % beatPeriodUs;
    digitalWrite(PIN_LED, phaseUs < (uint32_t)BEAT_LED_MS * 1000UL ? HIGH : LOW);
}

// =============================================================================
void setup() {
    pinMode(PIN_SYNC_OFF, OUTPUT);
    digitalWrite(PIN_SYNC_OFF, HIGH);   // start on the TIME knob
    pinMode(PIN_CLK_OFF, OUTPUT);
    digitalWrite(PIN_CLK_OFF, LOW);     // clock divider runs, this board drives D5
    pinMode(PIN_DIV_DOWN, INPUT_PULLUP);
    pinMode(PIN_DIV_UP, INPUT_PULLUP);
    pinMode(PIN_LED, OUTPUT);
    digitalWrite(PIN_LED, LOW);

    Serial.begin(115200);
    Wire.begin();
    Wire.setClock(100000);
    Wire.setWireTimeout(3000, true);    // never hang if the echo board is unpowered

    pinMode(PIN_TAP, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(PIN_TAP), tapIsr, FALLING);
    counterBegin();
    displayBegin();
    gateStartUs = micros();
    gateStartCount = counterRead();

    dacWrite(modelCodeForMs(300.0));    // harmless: the sink is held off while SYNC_OFF is high
    Serial.println(F("echo v1 sync: tap D2 to sync, D8/D9 = division, hold both 1 s = sync on/off"));
    printStatus();
}

void loop() {
    tapService();
    buttonsService();
    delayService();
    dacProbeService();
    ledService();
    displayService();
}
