// =============================================================================
//  echo_controls.ino  -  tap tempo, TEMPO pot, SYNC and note divisions for the echo
// =============================================================================
//  Breadboard: Arduino Mega 2560, old/breadboard/kicad/echo_controls_bb
//  Later:      Arduino UNO + echo shield + control board (same logic, other backends,
//              see config.h)
//
//  Controls
//    TAP (D2)        tap 2+ times: tempo = average of the last 4 intervals; a gap over 2 s
//                    starts again. Every tap also resets the beat phase.
//    TEMPO pot (A0)  40...240 BPM. Takes over from TAP only once it is moved; TAP takes
//                    over again on the next tap.
//    SYNC            toggles D4 (SYNC_OFF): LOW = Arduino sets the echo delay
//                    (SYNC LED on), HIGH = the TIME pot does (boot state, like the echo board).
//    ECHO DIV +/-    next longer / shorter note value for the echo.
//    DELAY DIV +/-   same for the delay board (no delay board yet: shown, not applied).
//    AUTO            toggles BPM detection: LED only, the detector is not built yet (A3).
//
//  Serial monitor, 115200 baud, newline: type "help".
// =============================================================================
#include "config.h"
#include "divisions.h"
#include "tap_tempo.h"
#include "panel.h"
#include "display.h"
#include "delay_time.h"

static float    bpm        = BPM_DEFAULT;
static uint8_t  echoDiv    = DIVISION_DEFAULT_ECHO;
static uint8_t  delayDiv   = DIVISION_DEFAULT_DELAY;
static bool     syncOn     = false;
static bool     autoOn     = false;
static bool     fixedMs    = false;       // "ms" command: hold a fixed delay until the tempo changes
static uint32_t beatOrigin = 0;           // micros() of a beat
static uint16_t potFiltered = 0;
static uint16_t potRef      = 0;
static bool     potOwns     = false;
static uint32_t lastPotMs   = 0;
static float    lastEchoMs  = -1;
static float    lastDelayMs = -1;

// ------------------------------------------------------------------ helpers
static void applyEcho(bool force) {
    if (!syncOn || fixedMs) {
        return;
    }
    float target = divisionMs(bpm, echoDiv);
    if (!force && fabs(target - lastEchoMs) < 0.5) {
        return;
    }
    lastEchoMs = target;
    float set = delaySetMs(target);
    Serial.print(F("ECHO "));
    Serial.print(DIVISIONS[echoDiv].name);
    Serial.print(F(" = "));
    Serial.print(target, 0);
    Serial.print(F(" ms"));
    if (fabs(set - target) > 3.0) {
        Serial.print(F("  OUT OF RANGE, set "));
        Serial.print(set, 0);
        Serial.print(F(" ms: try another division"));
    }
    Serial.println();
}

static void applyDelayBoard() {
    float target = divisionMs(bpm, delayDiv);
    if (fabs(target - lastDelayMs) < 0.5) {
        return;
    }
    lastDelayMs = target;
    Serial.print(F("DELAY "));
    Serial.print(DIVISIONS[delayDiv].name);
    Serial.print(F(" = "));
    Serial.print(target, 0);
    Serial.println(F(" ms (no delay board yet)"));
}

static void setTempo(float newBpm) {
    bpm = constrain(newBpm, BPM_MIN, BPM_MAX);
    fixedMs = false;
    displayBpm(bpm);
    applyEcho(false);
    applyDelayBoard();
}

static void setSync(bool on) {
    syncOn = on;
    digitalWrite(PIN_SYNC_OFF, on ? LOW : HIGH);
    delayEngage(on);
    panelSetLed(PANEL_LED_SYNC, on);
    Serial.println(on ? F("SYNC on: Arduino sets the echo delay") : F("SYNC off: TIME pot sets the echo delay"));
    applyEcho(true);
}

static void stepDivision(uint8_t &divIndex, int8_t step, char effect) {
    int next = (int)divIndex + step;
    if (next < 0 || next >= DIVISION_COUNT) {
        return;
    }
    divIndex = (uint8_t)next;
    displayDivision(effect, divIndex);
    if (effect == 'E') {
        fixedMs = false;
        applyEcho(true);
    } else {
        applyDelayBoard();
    }
}

static void printStatus() {
    Serial.print(F("BPM "));
    Serial.print(bpm, 1);
    Serial.print(F("  echo "));
    Serial.print(DIVISIONS[echoDiv].name);
    Serial.print(F("  delay "));
    Serial.print(DIVISIONS[delayDiv].name);
    Serial.print(F("  SYNC "));
    Serial.print(syncOn ? F("on") : F("off"));
    Serial.print(F("  AUTO "));
    Serial.println(autoOn ? F("on") : F("off"));
    delayPrintStatus(Serial);
}

static void printHelp() {
    Serial.println(F("bpm 120      set tempo"));
    Serial.println(F("sync         toggle SYNC"));
    Serial.println(F("div e 3      echo division index 0..7 (1/16 1/8T 1/8 1/4T 1/8. 1/4 1/4. 1/2)"));
    Serial.println(F("div d 5      delay-board division"));
    Serial.println(F("ms 350       fixed echo delay (turns SYNC on) until the tempo changes"));
    Serial.println(F("raw 128      raw digipot code 0..256 (DAC 0..4095 on the echo shield)"));
    Serial.println(F("cal 11.46 29.7   delay fit: ms per kohm, offset ms"));
    Serial.println(F("rab 9500     measured resistance of one MCP4151, ohms"));
    Serial.println(F("?            status"));
}

// ------------------------------------------------------------------ serial commands
static char line[40];
static uint8_t lineLen = 0;

static void handleLine(char *text) {
    char *cmd = strtok(text, " ");
    if (!cmd) {
        return;
    }
    char *a = strtok(NULL, " ");
    char *b = strtok(NULL, " ");
    if (!strcmp(cmd, "bpm") && a) {
        potOwns = false;
        potRef = potFiltered;
        setTempo(atof(a));
    } else if (!strcmp(cmd, "sync")) {
        setSync(!syncOn);
    } else if (!strcmp(cmd, "div") && a && b) {
        uint8_t idx = (uint8_t)constrain(atoi(b), 0, DIVISION_COUNT - 1);
        if (a[0] == 'e') {
            stepDivision(echoDiv, (int8_t)(idx - echoDiv), 'E');
        } else {
            stepDivision(delayDiv, (int8_t)(idx - delayDiv), 'd');
        }
    } else if (!strcmp(cmd, "ms") && a) {
        if (!syncOn) {
            setSync(true);
        }
        fixedMs = true;
        Serial.print(F("echo fixed at "));
        Serial.print(delaySetMs(atof(a)), 0);
        Serial.println(F(" ms"));
    } else if (!strcmp(cmd, "raw") && a) {
        fixedMs = true;
        delaySetRaw((uint16_t)atoi(a));
        delayPrintStatus(Serial);
    } else if (!strcmp(cmd, "cal") && a && b) {
        delaySetCalibration(atof(a), atof(b));
        applyEcho(true);
        delayPrintStatus(Serial);
    } else if (!strcmp(cmd, "rab") && a) {
        delaySetRab(atof(a));
        applyEcho(true);
        delayPrintStatus(Serial);
    } else if (!strcmp(cmd, "?")) {
        printStatus();
    } else {
        printHelp();
    }
}

static void serviceSerial() {
    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\r') {
            continue;
        }
        if (c == '\n') {
            line[lineLen] = 0;
            handleLine(line);
            lineLen = 0;
        } else if (lineLen < sizeof(line) - 1) {
            line[lineLen++] = c;
        }
    }
}

// ------------------------------------------------------------------ TEMPO pot
static void serviceTempoPot() {
    uint32_t now = millis();
    if (now - lastPotMs < 20) {
        return;
    }
    lastPotMs = now;
    potFiltered = (uint16_t)((potFiltered * 3UL + analogRead(PIN_TEMPO)) / 4);
    int diff = (int)potFiltered - (int)potRef;
    if (!potOwns && abs(diff) > POT_DEADBAND) {
        potOwns = true;
    }
    if (potOwns && abs(diff) >= 2) {
        potRef = potFiltered;
        float potBpm = BPM_MIN + (BPM_MAX - BPM_MIN) * potFiltered / 1023.0;
        setTempo(round(potBpm));
    }
}

// ------------------------------------------------------------------ beat LED
static void serviceBeatLed() {
    uint32_t period = (uint32_t)(60.0e6 / bpm);
    uint32_t phase = (micros() - beatOrigin) % period;
    static bool lit = false;
    bool on = phase < BEAT_LED_MS * 1000UL;
    if (on != lit) {
        lit = on;
        panelSetLed(PANEL_LED_BEAT, on);
    }
}

// ------------------------------------------------------------------ setup / loop
void setup() {
    Serial.begin(115200);
    pinMode(PIN_SYNC_OFF, OUTPUT);
    digitalWrite(PIN_SYNC_OFF, HIGH);          // TIME pot mode, as the echo's pull-up does
    panelBegin();
    displayBegin();
    delayBegin();
    tapBegin();
    potFiltered = analogRead(PIN_TEMPO);
    potRef = potFiltered;
    beatOrigin = micros();
    Serial.println(F("echo_controls: type help"));
    setTempo(BPM_DEFAULT);
    printStatus();
}

void loop() {
    float tapped;
    TapEvent e = tapService(tapped);
    if (e != TAP_NONE) {
        beatOrigin = tapLastMicros();
    }
    if (e == TAP_TEMPO) {
        potOwns = false;
        potRef = potFiltered;
        setTempo(tapped);
    }

    panelService();
    uint8_t pressed = panelPressed();
    if (pressed & _BV(BTN_SYNC))         { setSync(!syncOn); }
    if (pressed & _BV(BTN_ECHO_DIV_UP))  { stepDivision(echoDiv, +1, 'E'); }
    if (pressed & _BV(BTN_ECHO_DIV_DN))  { stepDivision(echoDiv, -1, 'E'); }
    if (pressed & _BV(BTN_DELAY_DIV_UP)) { stepDivision(delayDiv, +1, 'd'); }
    if (pressed & _BV(BTN_DELAY_DIV_DN)) { stepDivision(delayDiv, -1, 'd'); }
    if (pressed & _BV(BTN_AUTO)) {
        autoOn = !autoOn;
        panelSetLed(PANEL_LED_AUTO, autoOn);
        Serial.println(autoOn ? F("AUTO on (BPM detector not built yet: A3 reserved)") : F("AUTO off"));
    }

    serviceTempoPot();
    serviceBeatLed();
    displayService();
    serviceSerial();
}
