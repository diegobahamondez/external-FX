# Stack interface: control board <-> effect boards

What the control board (top of the stack) must know about the echo shield, and nothing more.
This file is the contract between the boards: change it first, then the boards.

Read on 13 Dec 2026 from `kicad\echo\echo.kicad_sch` (saved 13 Dec 14:28) and `kicad\echo\echo.kicad_pcb`
(saved 11 Dec). The board's pad nets match the schematic's netlist on every pin.
The schematic was saved again on 13 Dec 19:52 with one more note (see 8): its connections are unchanged.
**Decided** = agreed on 13 Dec 2026. **Open** = still to settle.

## 1. The stack

- Bottom to top: Arduino UNO R3, echo shield, (delay shield, later), control board.
- Echo board: 99.0 x 53.84 mm, a UNO shield extended about 15 mm to the right, all four UNO holes kept.
- Every Arduino pin runs through the whole stack on stacking headers (sockets on top of the echo board).
- Gap to the board above: 8.5 mm when that board also uses stacking headers. With plain 2.54 mm male
  headers the plastic body adds about 2.5 mm (standard parts assumed, not measured).
- Nothing taller than 6.5 mm fits under a board (capacitors 5.5 mm). Pots and the reverb module therefore sit
  on the control board only, on its top side.
- With a control board fitted, the echo board is built WITHOUT its own pots (RV1, RV2, RV4, RV5) and
  without J1 (DC jack). A pot is fitted on one board or the other, never both.
- J3 / J4 are fitted on the echo board and left unplugged when a control board is used (see 4).

## 2. Arduino header pins

| Pin | On the echo board | On the control board |
| --- | --- | --- |
| VIN | +12V rail of the whole stack (about 11-11.6 V, never above 12 V) | power in |
| GND | D GND (digital / power return) | power return |
| 5V | not connected | the Arduino's own 5 V: delay pot only, small loads |
| 3V3, IOREF, RESET, AREF | not connected | pass through |
| A0 | DELAY_POT: DC control voltage 0-5 V (100 nF to D GND on the echo) | delay pot wiper, see 4 |
| A1, A2, A3 | not connected | **free**: display, buttons, LED |
| A4 / A5 | I2C, 4.7 k pull-ups to the echo's +5V. Address 0x62 = echo DAC, 0x63 reserved for the delay DAC | may share the bus, other addresses |
| D0 / D1 | not connected | USB serial: leave alone |
| D2 | TAP: 10 k pull-up to the echo's +5V, active low | tap button, see 4 |
| D3 | SYNC_IN: 10 k pull-up, reserved (sync / MIDI clock in) | not used yet |
| D4 | SYNC_OFF, Arduino output, 10 k pull-up. HIGH = TIME pot sets the delay, LOW = Arduino sets it | do not use |
| D5 | delay clock count, open drain, shared by the effect boards | do not use |
| D6 | CLK_OFF of the echo board | do not use |
| D7 | reserved: CLK_OFF of the delay board | do not use |
| D8 ... D13 | not connected | **free**: display, buttons, LED |

Arduino pins carry power and digital control only. Never audio, never the audio pots.

## 3. Controls connector: the four pots of an effect board

Echo side: `J2`, JST PH 2.0 mm, 10 pin, side entry, SMD `S10B-PH-SM4-TB`, on the right edge. Plug: `PHR-10`.

**Decided:** the control board has two of these, one for the echo and one for the delay board, with the same
pinout. The delay board will be designed to this table.

| Pin | Signal | Connects to |
| --- | --- | --- |
| 1 | WET (echo signal, audio) | CW end of FEEDBACK pot and CW end of ECHO LVL pot |
| 2 | FB wiper | FEEDBACK pot wiper |
| 3 | A GND | CCW end of FEEDBACK pot |
| 4 | TIME | TIME pot, CCW end |
| 5 | TIME_RTN | TIME pot wiper (CW end left open) |
| 6 | HPF_CTL | ECHO BASS pot, wiper + CW end tied together |
| 7 | A GND | ECHO BASS pot, CCW end |
| 8 | A GND | spare ground |
| 9 | A GND | CCW end of ECHO LVL pot |
| 10 | ECHO LVL wiper | ECHO LVL pot wiper |

| Pot | Value | Part on the echo BOM | Clockwise = |
| --- | --- | --- | --- |
| TIME | 50 k linear (B), used as a 2-terminal variable resistor | Bourns PTV09A-4020F-B503 | longer delay |
| FEEDBACK | 50 k linear (B) | PTV09A-4020F-B503 | more repeats |
| ECHO LVL | 50 k linear (B) | PTV09A-4020F-B503 | more echo (CCW = none) |
| ECHO BASS | 100 k log (A), 2-terminal to A GND | PTV09A-4015U-A104 | fuller echo bass |

Rules:

- Keep the values: the echo levels and filter corners were calculated with them.
- **TIME_RTN (pin 5) is not a ground.** The echo board switches it. Keep both TIME pins off every ground.
- A GND is that effect board's audio ground. It meets D GND at one point only, on the effect board. On the
  control board each connector and its four pots form an island that touches nothing else: not D GND, not
  the header GND pins, not the other island.
- Pin 1 carries audio and TIME sets the delay clock: short traces, away from I2C, D5 and the display lines.
- Pot footprint: `Potentiometer_Bourns_PTV09A-4_Single_Vertical_DatasheetPins` in `kicad\lib\fx-parts.pretty`
  (pin 1 = CCW end). KiCad's stock `Potentiometer_Bourns_PTV09A-1_Single_Vertical` has pins 1 and 3 mirrored:
  the knobs would turn backwards.
- **Open:** the cable. PHR-10 to PHR-10, pin 1 to pin 1. Choose the cable (straight or reversed crimp)
  before placing the control board's connectors, and number them to match.

## 4. Tap button and delay pot

**Decided:** through the header pins, no cable. `J3` and `J4` are fitted on the echo board but left
unplugged when a control board is used. Changed on 13 Dec 2026 from "stay unfitted": the echo boards
were ordered with both connectors in the BOM and placement files of 11 Dec.

- Tap button: between D2 and GND, with 1 k in series on the control board. The 10 k pull-up is on the echo
  board; the firmware also enables the Arduino's internal pull-up so the button works without the echo.
- Delay pot: between the Arduino 5V pin and GND, wiper to A0 through 1 k on the control board.
- D3 (SYNC_IN) stays reserved.
- Never a pot in `J4` and the control board's delay pot at the same time: A0 would read a mix of the two.
- The delay board has no `J3` / `J4`.

For reference, the two connectors on the echo board (JST PH 2.0 mm, side entry, through hole):

| Pin | J3 tempo (4 pin) | J4 delay pot (3 pin) |
| --- | --- | --- |
| 1 | +5V (echo's own regulator) | +5V (echo's own regulator) |
| 2 | TAP -> 1 k -> D2 | wiper -> 1 k -> A0 |
| 3 | SYNC_IN -> 1 k -> D3 | D GND |
| 4 | D GND | |

## 5. Audio

- Audio enters and leaves an effect board only through its two 3.5 mm stereo jacks on the left edge:
  PJ1 = IN, PJ2 = OUT. Tip = left, ring = right, sleeve = A GND.
- Line level about 0 dBu, AC coupled, output 470 ohm per channel, input 10 k or more.
- Every board passes its input (dry) at unity gain, not inverted, in stereo, and adds its effect on top.
- There is no audio on the headers, and pin 1 of the controls connector is only the pot feed.
- **Decided:** the reverb on the control board is one more effect in the chain, with its own IN and OUT
  jacks and a patch cable from the previous board's OUT.

## 6. Reverb module on the control board

- Part: Belton / Accutronics **BTDR-2H, Medium decay**. Symbol `btdr-2h` in `kicad\lib\fx-parts.kicad_sym`.
  Earlier draft: `old\kicad\fx_unit_from_scratch\reverb.kicad_sch`. Breadboard notes:
  `old\docs\phase3_reverb_stage_wiring.md`.
- Pins: 1 +5V, 2 power GND, 3 input, 4 signal GND (joined to pin 2 inside), 5 output 2, 6 output 1.
- Reported by distributor pages, not read from the datasheet: 5 V, 60-100 mA, input 10 k and 1.5 V peak
  maximum, output 220 ohm, body about 38 x 28 mm and 10-12 mm tall.
- Its 5 V is not available from the echo board: the control board needs its own 5 V from VIN.
  A linear regulator drops (11.6 - 5) V x 0.1 A = 0.66 W at the module's maximum current.
- **Open:** the footprint. The old draft used a 1x06 pin header as a stand-in; the real one has to be drawn
  from the datasheet's mechanical drawing.

## 7. Control board contents

**Decided:** four echo pots, four delay pots, reverb module with its controls and jacks, tap button, delay
pot, 4-digit display (TM1637 module), note-division buttons, beat LED.

**Open:**

1. Board size. The list above does not fit the echo's 99 x 54 mm outline.
2. Which reverb controls.
3. How the reverb's audio ground meets D GND, with the two pot islands kept separate.
4. Pin assignment of display, buttons and LED on A1-A3 and D8-D13.

## 8. J4 delay pot: questions and answers (13 Dec 2026)

The same summary is a note on the echo schematic, above "JLCPCB ASSEMBLY CORRECTIONS".

**What is J4 for?** A 3-pin plug (JST PH, side entry) for an off-board pot that the Arduino reads. It is not
in the audio path. Pinout in section 4. On the echo board the wiper goes through R47 (1 k) to A0, with C38
(100 nF) from A0 to D GND.

**What does the pot do, and does it set the delay of both the echo and the delay board?**

- One pot, one A0 reading for the whole stack. It acts only in Arduino mode (SYNC_OFF low). Otherwise each
  board's own TIME pot sets its delay and this pot is ignored.
- D4 (SYNC_OFF) is common, so both boards follow the Arduino together. One board cannot stay on its TIME
  pot while the other is synced.
- Each board has its own DAC (0x62 echo, 0x63 delay), so the two delay times can differ.
- **Open:** what the pot position means (tempo, delay time or note division). The new firmware defines it.
  The code in `firmware` is outdated and is not a reference.

**Why is it on the echo board and not on the control board?** When the tempo sync was added to the echo
(commit of 11 Dec), off-board controls reached an effect board by JST cable, as the four pots do through
`J2`. On 13 Dec the tap button and the delay pot were moved to the header pins (section 4). `J3` and `J4`
still let an echo and an Uno run synced with a wired pot and button, without a control board.

**The echo boards were ordered with J3 and J4 fitted. Is that a problem?** No. Unplugged, they are open
connectors. With a control board, leave both unplugged.
