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
| A1, A2, A3 | not connected | A3: BPM envelope in. A1, A2: spare, on the expansion connector (see 7) |
| A4 / A5 | I2C, 4.7 k pull-ups to the echo's +5V. Address 0x62 = echo DAC, 0x63 reserved for the delay DAC | may share the bus, other addresses |
| D0 / D1 | not connected | USB serial: leave alone |
| D2 | TAP: 10 k pull-up to the echo's +5V, active low | tap button, see 4 |
| D3 | SYNC_IN: 10 k pull-up, reserved (sync / MIDI clock in) | not used yet |
| D4 | SYNC_OFF, Arduino output, 10 k pull-up. HIGH = TIME pot sets the delay, LOW = Arduino sets it | do not use |
| D5 | delay clock count, open drain, shared by the effect boards | do not use |
| D6 | CLK_OFF of the echo board | do not use |
| D7 | reserved: CLK_OFF of the delay board | do not use |
| D8 ... D13 | not connected | D8 / D12: display (TM1637). D9: spare, on the expansion connector. D10, D11, D13: spare |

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
- The control board also has BPM IN / THRU: two jacks wired in parallel, ahead of the echo, with a
  high-impedance tap for tempo detection (see 7). It adds nothing to the audio.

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

All decided on 13 Dec 2026 unless marked **Open**. Concept panel plan: `docs\control-panel-plan.png`. It was drawn
before the BPM detector was added: the BPM jacks, the AUTO button and LED are not in it yet.

### Panel

| Kind | Count | Items |
| --- | --- | --- |
| Pots | 11 | 4 echo (J2 table), 4 delay (same table), REV LVL, REV TONE (damping), TEMPO (A0, the delay pot of section 4) |
| Buttons | 7 | TAP (D2), SYNC, AUTO, ECHO DIV up, ECHO DIV down, DELAY DIV up, DELAY DIV down |
| LEDs | 4 | BEAT, SYNC (on = Arduino sets the delay), AUTO (BPM detection on), POWER (no pin) |
| Display | 1 | 0.56 in 4-digit common-anode 7-segment, driven by a TM1637 chip on the board (not the module). Shows BPM, and each effect's division for a moment after a DIV press |
| Board edge | 9 | REV IN, REV OUT, BPM IN, BPM THRU (3.5 mm stereo), DC jack, expansion connector, 2 x PH-10 pot connectors, (UNO headers underneath) |

- DIV up = next longer note division, DIV down = next shorter. Each effect keeps its own division.
- SYNC toggles D4 for both boards together (D4 is common, see 8).
- AUTO switches tempo detection on / off. TAP always overrides the detected tempo.
- Reverb controls: level and tone only. No pre-delay: the BTDR-2H decay is fixed and pre-delay would need
  another delay chip.

### Arduino pins

| Arduino pin | Use |
| --- | --- |
| A0 | TEMPO pot (section 4) |
| A3 | BPM envelope in, 0-5 V |
| A4 / A5 | I2C: MCP23017 at 0x20 (A0-A2 to D GND) |
| D2 | TAP, direct (timing) |
| D8 | TM1637 CLK |
| D12 | TM1637 DIO |
| A1, A2, D9 | **spare**, brought to the expansion connector |
| D10, D11, D13 | **spare** (D13 = UNO's onboard LED) |

- The display stays off D9-D11, the only PWM pins left. D9 / D10 lose hardware PWM if the firmware counts D5
  with Timer1.

| MCP23017 | Use |
| --- | --- |
| GPA0-GPA3 | ECHO DIV up, ECHO DIV down, DELAY DIV up, DELAY DIV down (internal pull-ups, active low) |
| GPA4 | SYNC button |
| GPA5 | AUTO button |
| GPA6 | spare input |
| GPA7 | SYNC LED (GPA7 / GPB7 are output-only in Microchip's current datasheet) |
| GPB7 | BEAT LED |
| GPB0 | AUTO LED |
| GPB1-GPB6 | spare |

- Buttons are polled over I2C every few ms; the INT pins stay unconnected.

### Power

- DC jack 12 V (same part as the echo's J1) -> SS14 reverse-polarity diode (as on the echo) -> bulk capacitor
  -> VIN header pin, which feeds the whole stack.
- Two L78M05 (LCSC C58069, as on the echo), each with copper under its tab for about 0.7 W:
  - **5V_REV**: the BTDR-2H only, kept quiet.
  - **5V_DIG**: TM1637 and display (multiplexed, pulsed current), MCP23017, LEDs, the BPM detector's 5 V op-amp,
    expansion connector pin 1.
- The Arduino's 5V pin feeds the TEMPO pot only (section 4).

### Reverb section

- BTDR-2H, REV IN and REV OUT jacks (PJ-307, LCSC C2939173, as on the echo).
- About three OPA1678 (as on the echo): stereo dry pass at unity, L + R to a mono feed kept under the module's
  1.5 V peak input, output 1 -> wet L and output 2 -> wet R, TONE low-pass, LEVEL, output mix at 470 ohm.
  Mid-supply reference from 12 V. The dry + wet structure is taken from the echo.

### BPM detection

- Listens to the music before any effect: mixer's X:FX send -> **BPM IN**; **BPM THRU** -> echo IN. The two
  jacks are wired in parallel (passive), so the chain's audio is untouched and no Y-cable is needed.
  The Xone:43 user guide indicates the return is not fed back into the send (to confirm by ear).
- Alternative by cable only: the mixer's REC OUT into BPM IN gives detection at all times, but it carries the
  effects whenever they are turned up.
- Limitation: with the Xone's Dry/Wet fully dry nothing reaches the send (user guide). The Arduino then holds the
  last tempo and locks again within a few beats.
- Circuit: L + R summed at high impedance (100 k or more, so the send is not loaded) -> low-pass about 150 Hz
  (kick) -> precision rectifier and RC envelope -> rail-to-rail op-amp on 5V_DIG (cannot exceed 5 V) -> 1 k -> A3.
  About two dual op-amps, diodes and passives, about 1-2 USD.
- Firmware: adaptive threshold, averaging of beat intervals, no sensitivity pot.
- Its ground is the control board's audio ground, like the reverb's (open item 2).

### Other parts

- 11 x PTV09A-4020F (20 mm flatted shaft) for every panel pot, including the 100 k log one: the echo's
  PTV09A-4015U (15 mm, knurled) would not reach through the panel. Echo / delay values per section 3; reverb
  and TEMPO values chosen with the schematic.
- 2 x JST PH 10-pin pot connectors, pinout per section 3.
- TM1637 (SOP-20) with CLK / DIO pull-ups and decoupling; MCP23017 (SOIC-28), RESET pulled high, 100 nF.
- 7 tactile switches with printed caps and 4 LEDs with light guides or spacers, chosen with the panel height.
- UNO male headers (1x10, 2 x 1x8, 1x6) on the underside, hand-soldered; the UNO's 4 M3 holes.

### Expansion board and future effects

- Only two more effects are planned: **distortion / bitcrusher** and **phaser / flanger with a synced sweep**.
  No trans / gate.
- Their control voltages come from their own MCP4725 DACs on I2C, never from PWM: MCP4725A0 (0x60 / 0x61)
  or MCP4725A2 (0x64 / 0x65). 0x62 / 0x63 stay with echo / delay.
- Their pots and buttons go on a separate **expansion board** beside the control board. Each future effect board
  cables its pots straight to the expansion board (its own controls connector, as J2 does for the echo). No
  audio and no pot signal passes through the control board or the expansion connector.
- The expansion board reads its buttons through its own MCP23017 at 0x21 (A0 high).
- Expansion connector, digital only: 2x5 shrouded IDC box header 2.54 mm (keyed), ribbon cable.

| Pin | Signal | Pin | Signal |
| --- | --- | --- | --- |
| 1 | +5V (5V_DIG) | 2 | D GND |
| 3 | SDA (A4) | 4 | D GND |
| 5 | SCL (A5) | 6 | D GND |
| 7 | A1 (spare, analog) | 8 | D9 (spare, PWM) |
| 9 | +12V (VIN, for the expansion's own needs) | 10 | A2 (spare, analog) |

- Ground between SDA and SCL. I2C at 100 kHz, ribbon 30 cm or less.
- The I2C bus also sets the delay times: a fault on the expansion cable can stop tempo sync, never the audio.

### Layout and build

- Board about 134 x 100 mm. Left edge flush with the echo's left edge (the echo's jack plugs stay clear), UNO
  holes and headers at the echo's positions, overhang 46 mm to the back and 35 mm past the UNO's USB end.
- The bottom edge (TAP / SYNC row) faces the user.
- Left edge: REV IN / OUT at the top, BPM IN / THRU below them (about y 36 and 50 in the plan's frame), clear
  of the echo's jacks underneath (y 79.5 and 92.3). The MCP23017 moves elsewhere.
- Enclosure: 3D printed, the control board directly under the printed top panel.
- Built by JLCPCB with assembly, parts on the top side only. Hand-soldered: BTDR-2H (not sold by LCSC) and the
  UNO header pins on the underside.

### Open

1. Final board size, once the footprints are placed.
2. How the audio ground (reverb and BPM detector) meets D GND, with the two pot islands kept separate.
3. BTDR-2H footprint (section 6).
4. Panel height, pot shaft length against knob grip, button caps, LED light guides: with the enclosure.
5. The PH-10 cable (section 3).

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
