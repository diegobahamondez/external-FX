# Echo controls breadboard (Arduino Mega 2560)

Prototype of the control board's echo controls and tap tempo, built from the parts in
`old\ordered_components.csv` while the echo PCB is on its way. Made on 14 Dec 2026.

| What | Where |
| --- | --- |
| Schematic (KiCad 10) | `kicad\echo_controls_bb\echo_controls_bb.kicad_sch`, PDF: `echo_controls_bb.pdf` |
| Firmware (Arduino IDE, board "Arduino Mega or Mega 2560") | `firmware\echo_controls\echo_controls.ino` |

The firmware has not been compiled here (no Arduino toolchain on this PC): expect to fix small
compile errors on the first build.

## What the blocks are

Every part has a `Role` field:

- **control board (transfer)**: panel controls (TAP, SYNC, AUTO, 4 x DIV, TEMPO pot, 4 LEDs),
  the echo pot set (TIME, FEEDBACK, ECHO LVL, ECHO BASS) and the 5V_DIG regulator. Draw them the
  same on the control board. Only the far end changes: the buttons and LEDs go to the MCP23017
  instead of Mega pins, the four echo pots go to the PH-10 connector instead of the breadboard echo.
- **echo board stand-in**: copies of echo-board parts (`Echo_ref` field names the original):
  the PT2399 audio path, its 5 V and VBIAS, the TAP / SYNC_OFF pull-ups, the A0 filter.
- **breadboard only**: the Mega, the 12 V terminal, the MCP4151 chain and the LM393 switch.

## How the delay time is set without the echo board

| Echo board | Breadboard |
| --- | --- |
| MCP4725 DAC + MCP6001 + MMBT3904 current sink on PT2399 pin 6 | 4 x MCP4151-103 in series, 2 k in front, one shared CS |
| Q3 (2N7002) grounds TIME_RTN while D4 is HIGH | LM393 open-collector output does the same |
| Q2 turns the sink off while D4 is HIGH | firmware opens every MCP4151 wiper (TCON) |
| 74HC4040 counts the PT2399 clock on D5 (closed loop) | none: open loop, calibrated by ear |

Range with nominal parts: R = 2.3 k ... 42.3 k, about 56 ... 514 ms in 1.8 ms steps
(t = 11.46 ms/k x R + 29.7 ms). The MCP4151 is +-20 %: the top end can be anywhere from about
420 to 600 ms. At 120 BPM everything from 1/16 to 1/4 fits; 1/4. and 1/2 do not (the serial
monitor says OUT OF RANGE).

D4 keeps its stack meaning: HIGH (boot) = TIME pot sets the delay, LOW = Arduino. The SYNC LED is on
while the Arduino sets it.

## Mega pins

| Mega | Net | On the UNO / control board |
| --- | --- | --- |
| D2 | TAP (1 k + button to GND) | D2, same |
| D4 | SYNC_OFF | D4, same |
| A0 | DELAY_POT / TEMPO (1 k from the wiper) | A0, same |
| D22 ... D27 | ECHO DIV +, ECHO DIV -, DELAY DIV +, DELAY DIV -, SYNC, AUTO | MCP23017 GPA0 ... GPA5 |
| D29 / D30 / D37 | SYNC / BEAT / AUTO LED | GPA7 / GPB7 / GPB0 |
| D51 / D52 / D53 | MCP4151 SDI (via 1 k each) / SCK / CS | not on the control board |
| D8 / D12 | free for a TM1637 module (set `USE_TM1637 1` in `config.h`) | TM1637 CLK / DIO |
| D20 / D21 | free for I2C modules (MCP23017, MCP4725) | A4 / A5 |
| D3, D5, D6, A3 | reserved, not connected | SYNC_IN, clock count, CLK_OFF, BPM envelope |

D22-D29 are the Mega's PORTA and D30/D37 are PC7/PC0, so the firmware uses the MCP23017's bit
masks unchanged.

## Build order

1. Power: 12 V adapter on J1 (no reverse-polarity diode on hand: check the polarity), two 7805s
   (U1 = echo 5 V, U2 = 5V_DIG). The Mega takes 12 V on VIN. Its own regulator gets warm at 12 V.
2. Controls only: Mega, buttons, LEDs, TEMPO pot. Flash, open the serial monitor at 115200 baud,
   type `help`. Tap tempo, DIV, SYNC and the BEAT LED work without any audio.
3. PT2399 echo (U8, U9, U10 and their parts) with the four echo pots, TIME pot mode first (SYNC off).
4. MCP4151 chain + LM393. Press SYNC: the TIME pot drops out and the tap tempo sets the delay.

## Calibrating the delay

- `raw 0` ... `raw 256` sets the chain directly; `ms 300` sets a fixed delay.
- Measure the delay (scope on the input and WET, or a click recorded into a DAW) at two codes,
  then enter the fit with `cal <ms per kohm> <offset ms>`, or correct the chain's resistance with
  `rab <ohms per chip>`. `?` prints the current values.
- Copy the final numbers into `config.h` (`PT_MS_PER_KOHM_DEFAULT`, `PT_MS_OFFSET_DEFAULT`, `DP_RAB_DEFAULT`).

## Not on the breadboard (no parts on hand)

- Display: no TM1637 / 7-segment. BPM and divisions print on the serial monitor. The TM1637 driver
  is in `display.cpp`, used on the UNO build or with `USE_TM1637 1`.
- MCP23017: the Mega's pins stand in. The I2C backend is in `panel.cpp` (UNO build).
- BPM detector: needs diodes (1N4148) and its circuit is not designed yet. The AUTO button and LED
  only toggle. A3 stays free.
- Reverb section, delay board, audio jacks (use 3.5 mm breakouts or cut patch cables for J2 / J3).

## Substitutions against the echo board's values

21.5 k -> 22 k (output gain 3.2 instead of 3.15), 1.5 k -> 1 k + 470 (R25 + R26),
1 M -> 220 k (R24: lowest BASS corner 23 Hz instead of 17 Hz), 47 pF -> 22 pF, OPA1678 -> TL072
on 12 V with VBIAS = 6 V, 0.33 uF -> 100 nF on the regulator input.
