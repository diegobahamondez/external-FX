# ICD-1: Brick connector (electrical interface)

| Doc | Revision | Status | Date |
| --- | --- | --- | --- |
| ICD-1 | 1.1 | Agreed | 18 Dec 2026 |

The electrical contract between the control brick, the effect bricks and the end cap. **Change this file first,
then the boards.** Mechanics of the connector (positions, pegs, heights) are in
[ICD-2](ICD-2-brick-mechanics.md); the DSP brick's I2C messages in [ICD-3](ICD-3-dsp-brick-i2c.md). Rationale:
[ADR-002](../decisions/ADR-002-brick-connector.md), [ADR-004](../decisions/ADR-004-position-sel-and-ladder.md).

## 1. Parts

| Side | Part | LCSC | Footprint (`kicad/lib/fx-parts.pretty`) |
| --- | --- | --- | --- |
| Left edge of a brick, end cap | HCTL PZ254-2-13-W-8.5 pin header, 2x13, 2.54 mm, right angle | C2894993 | `BrickConn_HCTL_2x13_RA_Header_LeftEdge` |
| Right edge of a brick, control brick | HCTL PM254-2-13-W-8.5 socket, 2x13, 2.54 mm, right angle | C2897433 | `BrickConn_HCTL_2x13_RA_Socket_RightEdge` |

- The control brick has only the socket (right), the end cap only the header (left), an effect brick both. Power
  flows to the right, so the open end of a stack is always a touch-safe socket.
- Gold-plated contacts where offered. Hand-soldered.
- Pin n: position ceil(n / 2) from the front, odd n = lower row, even n = upper row, on header and socket; the odd
  (lower) row is the hole row nearer the board edge on both parts. Our footprints carry this numbering.
- **No hot-plugging.** Switch the stack off (pull the DC jack) before adding or removing a brick.

## 2. Pinout

| Pin | Signal | Pin | Signal |
| --- | --- | --- | --- |
| 1 | CHAIN_L (audio, left to right) | 2 | A GND |
| 3 | CHAIN_R | 4 | A GND |
| 5 | RET_L (audio, right to left, passed unchanged) | 6 | A GND |
| 7 | RET_R | 8 | A GND |
| 9 | D GND | 10 | D GND |
| 11 | VIN 12 V | 12 | VIN 12 V |
| 13 | D GND | 14 | +5V_REF (from the control brick, 50 mA max) |
| 15 | SDA | 16 | D GND |
| 17 | SCL | 18 | SYNC_OFF (common to all bricks) |
| 19 | CLK_COUNT (open drain, shared) | 20 | BTN (DIV buttons of PT2399 bricks, analog) |
| 21 | LADDER (position ladder) | 22 | SEL1 |
| 23 | SEL2 | 24 | SEL3 |
| 25 | SEL4 | 26 | SEL5 |

Audio pins sit at one end, each beside an A GND pin, separated from the digital pins by two D GND pins. **No audio
on any pin but 1-8.**

## 3. Audio (pins 1-8)

- CHAIN enters a brick on its left, goes through its effect and leaves on its right. RET runs straight through every
  brick, untouched. The end cap joins CHAIN to RET.
- Line level about 0 dBu, AC coupled, stereo, unbalanced. Every effect brick: input 10 k or more (18 k as built),
  output 470 ohm per channel, passes its input (dry) at unity gain, not inverted, and adds its effect on top
  ([ADR-005](../decisions/ADR-005-analog-dry-path.md)).
- A standalone build wires its 3.5 mm FX IN / FX OUT jacks in parallel with the CHAIN pins (section 8).

## 4. Power and grounds

- **VIN** (pins 11, 12): 12 V from the control brick's DC jack through its Schottky diode. About 3 A per pin; the DC
  adapter, not the connector, sets the budget. Every brick makes its own 5 V / 3.3 V from VIN.
- A brick built standalone can also feed VIN from its own DC jack through its own SS14: a diode-OR, so neither
  supply can back-feed or short the other.
- **+5V_REF** (pin 14): from the control brick's +5V through 10 ohm, 50 mA max.
- **Grounds:** every brick joins its A GND and D GND at one point of its own (a net tie at its codec or clock logic).
  The row then has one ground, carried on separate pins: audio return on 2, 4, 6, 8; power and logic return on
  9, 10, 13, 16 ([ADR-006](../decisions/ADR-006-grounds.md)).

## 5. Logic levels and pull-ups

- The bus is **5 V logic**. Pull-ups live on the control brick only.
- **I2C** (pins 15, 17): 100 kHz, 4.7 k to +5V on the control brick. A 3.3 V brick needs its own level shifter
  (the DSP brick uses BSS138s). Address map in section 7.
- **SEL1-SEL5, SYNC_OFF**: open drain on the control brick (it pulls low or lets go, never drives high), 4.7 k to
  +5V, then 1 k in series to the connector. High is about 4.1 V into a DSP brick's 10 k / 15 k divider (2.4 V at
  its GPIO). At the control brick's boot the lines are high until its firmware starts: a PT2399 brick's clock
  divider is held for a moment, a DSP brick only acts when addressed.
- **SYNC_OFF** (pin 18): common to all bricks. High = sync off, every brick follows its own knobs; low = the
  control brick sets the tempo. Toggled by the control brick's SYNC button.
- **CLK_COUNT** (pin 19): open drain, shared by the PT2399 bricks, 2.2 k to +5V on the control brick, which counts
  its edges to measure a PT2399 brick's delay clock. Up to about 1.4 MHz (PT2399 clock / 16 at a 30 ms delay): the
  2.2 k gives the rising edge time to cross the input threshold with the capacitance of a full stack. A brick's
  driver must sink 2.3 mA.

## 6. Position: SEL lines, LADDER and BTN

**SEL lines shift by one at every brick.** A brick uses SEL1 from its left as its own select line and passes
SEL2..SEL5 out on its right as SEL1..SEL4 (its right SEL5 stays open). The first brick after the control brick
always sees the control brick's SEL1, the second SEL2, and so on: positions without jumpers.

- In normal operation the control brick holds every SEL line low and releases one (pull-up: high) to select that
  position. With no control brick, each brick's own pull-down keeps its SEL1 low.
- A PT2399 brick uses its SEL as **CLK_OFF**: high = clock divider in reset, CLK_COUNT released.
- A DSP brick reads its SEL1 on a GPIO for I2C address assignment ([ICD-3](ICD-3-dsp-brick-i2c.md)).

**LADDER** runs from the control brick (+3V3 through a 4.7 k sense resistor) through two equal 1 k resistors in
every brick (1 %) to D GND in the end cap.

- The control brick reads the sense node (ADC) to know how many bricks there are.
- Each PT2399 brick's DIV- button connects BTN to the ladder at its left end, DIV+ at its middle. The control
  brick reads BTN (ADC): the voltage gives the brick and the button. One button at a time; two resistors per
  brick, no chip, any order.
- The DSP brick keeps its two ladder resistors (position count) but its buttons are not on BTN: its own MCU
  reads them and reports them over I2C.
- The sense resistor is fed from the ADC's reference rail (+3V3), so regulator tolerance and loads on +5V_REF do
  not move the readings (ratiometric).
- BTN has 1 M to D GND and 10 nF (10 ms) on the control brick.
- **No end cap:** LADDER floats at 3.3 V and the audio return is open; the control brick detects it.
- Margins (1-5 bricks: counts 51 ADC counts apart or more, adjacent buttons 70 or more): see
  [analyses](../verification/analyses.md#2-ladder-and-stack-size).

**Stack size: 5 effect bricks at most**, set by the five SEL lines (a 6th brick receives none). Other limits are
further out ([analyses](../verification/analyses.md#2-ladder-and-stack-size)).

## 7. I2C address map

| Address | Device | Where |
| --- | --- | --- |
| 0x10 | ES8388 codec | control brick and DSP brick, each on its **own local** I2C bus, never on the stack bus |
| 0x30 | DSP brick, default at boot | stack bus |
| 0x31-0x35 | DSP brick after address assignment (0x30 + position) | stack bus |
| 0x60 / 0x61 | MCP4725A0: future distortion / phaser bricks (if built as their own boards) | stack bus |
| 0x62 | MCP4725A1: echo brick DAC | stack bus |
| 0x63 | MCP4725A1: delay brick DAC | stack bus |
| 0x64 / 0x65 | MCP4725A2: reserve for future bricks | stack bus |

Addresses are per brick **type**: two bricks of the same PT2399 type collide. DSP bricks are the exception (by
position). Control voltages of future analog bricks come from their own MCP4725 DACs on I2C, never from PWM.

## 8. Safe defaults with no bus (standalone rule)

Every board works on its own or as a brick, same PCB ([ADR-003](../decisions/ADR-003-standalone.md)). For the
interface this means:

1. **Jacks on the CHAIN nets.** FX IN (tip CHAIN_L_IN, ring CHAIN_R_IN, sleeve A GND) and FX OUT (CHAIN_L_OUT /
   CHAIN_R_OUT), PJ-307 3.5 mm (C2939173), in parallel with the brick connectors. Unfitted or unplugged, they load
   nothing.
2. **Own power input.** DC jack XKB DC-005 (C381116), 12 V centre positive, into +12V through an SS14 (C2480,
   JLC-assembled on every board).
3. **Every input from the bus** (SEL, SYNC_OFF, CLK_COUNT, I2C) has a pull resistor or firmware default that gives
   normal free-running operation when nothing is connected: tempo from the brick's own knob, no clock sync, no I2C
   master expected. Firmware waits for the control brick's I2C, never requires it.
4. A PT2399 brick's SEL1 (= CLK_OFF) needs a pull-down so its clock divider runs free and its delay pot sets the time.
5. A standalone brick with its header fitted carries +12 V on the header pins: the case's left-wall cover is then
   required ([ICD-2](ICD-2-brick-mechanics.md#7-standalone-case-variant)).
