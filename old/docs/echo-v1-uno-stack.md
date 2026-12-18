# Echo v1 as built: the UNO stack (archived)

Moved here on 18 Dec 2026 from the appendix of `docs/stack-interface.md`, unchanged below the line. It describes the echo v1 boards ordered on 11 Dec 2026 (UNO shield stack): usable on the bench and with an UNO, nothing new is designed to it. Section numbers inside refer to the old contract, kept whole in `old/docs/stack-interface_2026-12-18.md`.

---

## Appendix: echo v1 as built (UNO stack, ordered 11 Dec 2026)

The echo boards ordered on 11 Dec 2026 use the UNO stack below. They stay usable on the bench and with an UNO,
but nothing new is designed to this. Kept for reference; written on 13 Dec 2026.

### A.1 The UNO stack

- Bottom to top: Arduino UNO R3, echo shield, (delay shield, later), reverb shield, control board.
  The audio order is set by the patch cables, not by the stack order.
- Echo board: 99.0 x 53.84 mm, a UNO shield extended about 15 mm to the right, all four UNO holes kept.
- Every Arduino pin runs through the whole stack on stacking headers (sockets on top of the echo board).
- Gap to the board above: 8.5 mm when that board also uses stacking headers. With plain 2.54 mm male
  headers the plastic body adds about 2.5 mm (standard parts assumed, not measured).
- Nothing taller than 6.5 mm fits under a board (capacitors 5.5 mm). Pots therefore sit on the control board
  only, on its top side. Every part of the reverb board stays under 6.5 mm (the BTDR-2H, 10-12 mm, would not).
- With a control board fitted, the echo board is built WITHOUT its own pots (RV1, RV2, RV4, RV5) and
  without J1 (DC jack). A pot is fitted on one board or the other, never both.
- J3 / J4 are fitted on the echo board and left unplugged when a control board is used (see 4).

### A.2 Arduino header pins

| Pin | On the echo board | On the control board |
| --- | --- | --- |
| VIN | +12V rail of the whole stack (about 11-11.6 V, never above 12 V) | power in |
| GND | D GND (digital / power return) | power return |
| 5V | not connected | the Arduino's own 5 V: delay pot only, small loads |
| 3V3, IOREF, RESET, AREF | not connected | pass through |
| A0 | DELAY_POT: DC control voltage 0-5 V (100 nF to D GND on the echo) | delay pot wiper, see 4 |
| A1, A2, A3 | not connected | A3: BPM envelope in. A1, A2: spare, on the expansion connector (see 7) |
| A4 / A5 | I2C, 4.7 k pull-ups to the echo's +5V. Address 0x62 = echo DAC, 0x63 reserved for the delay DAC | no I2C device on the control board: passed to the expansion connector |
| D0 / D1 | not connected | USB serial: leave alone |
| D2 | TAP: 10 k pull-up to the echo's +5V, active low | tap button, see 4 |
| D3 | SYNC_IN: 10 k pull-up, reserved (sync / MIDI clock in) | not used yet |
| D4 | SYNC_OFF, Arduino output, 10 k pull-up. HIGH = TIME pot sets the delay, LOW = Arduino sets it | do not use |
| D5 | delay clock count, open drain, shared by the effect boards | do not use |
| D6 | CLK_OFF of the echo board | do not use |
| D7 | reserved: CLK_OFF of the delay board | do not use |
| D8 ... D13 | not connected | D8 / D12: TM1637 (display, 6 buttons, 3 LEDs). D9: spare, on the expansion connector. D10, D11, D13: spare |

Arduino pins carry power and digital control only. Never audio, never the audio pots.

The reverb board uses VIN, GND and A4 / A5 only (I2C slave at 0x30 through a level shifter, section 6). Every other
pin passes through it on its stacking headers.

### A.3 Controls connector J2 (echo v1)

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
- Pot footprint of the Bourns PTV09A: `Potentiometer_Bourns_PTV09A-4_Single_Vertical_DatasheetPins` in
  `kicad\lib\fx-parts.pretty` (pin 1 = CCW end). KiCad's stock `Potentiometer_Bourns_PTV09A-1_Single_Vertical` has
  pins 1 and 3 mirrored: the knobs would turn backwards. Other pots: see "Panel pots" below.
- **Open:** the cable. PHR-10 to PHR-10, pin 1 to pin 1. Choose the cable (straight or reversed crimp)
  before placing the control board's connectors, and number them to match.

### A.4 Tap button and delay pot (echo v1 with the planned UNO control board)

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

### A.5 J4 delay pot: questions and answers (13 Dec 2026)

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
