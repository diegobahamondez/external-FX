# Echo and delay bricks (PT2399, v2): design description

| Doc | Board revision | Status | Date |
| --- | --- | --- | --- |
| DES-PT | not started | To redesign from the echo v1 (`kicad/echo`) | 18 Dec 2026 |

Redesign of the echo v1 (UNO shield, ordered 11 Dec 2026, archived in `old/docs/echo-v1-uno-stack.md`) to the brick
standard. The delay brick is the same board with the delay's values. Requirements PT- in
[requirements](../requirements.md); interfaces [ICD-1](../interfaces/ICD-1-brick-connector.md),
[ICD-2](../interfaces/ICD-2-brick-mechanics.md).

## 1. What changes from the echo v1

- No jacks (in a stack), no J1 DC jack, no J2-J4, no stacking headers: audio on CHAIN, power from VIN, pots and DIV
  buttons on the brick itself.
- CLK_OFF from the brick's SEL1 (instead of the UNO's D6 / D7), with a pull-down so the clock divider runs free and
  the TIME pot sets the delay when there is no control brick.
- DAC address by type: echo 0x62, delay 0x63 (MCP4725A1). Only one brick of each type per stack.
- DIV- / DIV+ on the BTN ladder ([ICD-1](../interfaces/ICD-1-brick-connector.md#6-position-sel-lines-ladder-and-btn)).
- Grounds per ICD-1: one A GND / D GND join on the brick (net tie at the clock logic, as the echo v1's NT1).
- Standalone option per ICD-1 section 8 (PJ-307 jacks, DC jack, SS14).
- PCB 59 x 95 mm. The echo v1 fitted 4 pots, 2 jacks, 4 connectors and the stacking headers in 99 x 54 mm.

## 2. Panel

| Brick | Knob 1 | Knob 2 | Knob 3 | Knob 4 | DIV buttons |
| --- | --- | --- | --- | --- | --- |
| Echo | TIME | FEEDBACK | LEVEL | BASS | echo note division |
| Delay | TIME | FEEDBACK | LEVEL | BASS | delay note division |

## 3. Pots (values and wiring from the echo v1, still valid)

| Pot | Value | Wiring | Clockwise = |
| --- | --- | --- | --- |
| TIME | 50 k linear (B), 2-terminal variable resistor | TIME to the CCW end, TIME_RTN to the wiper, CW end open | longer delay |
| FEEDBACK | 50 k linear (B) | WET to the CW end, FB to the wiper, A GND to the CCW end | more repeats |
| LEVEL | 50 k linear (B) | WET to the CW end, LVL to the wiper, A GND to the CCW end | more echo (CCW = none) |
| BASS | 100 k log (A), 2-terminal | HPF_CTL to the wiper and CW end, A GND to the CCW end | fuller echo bass |

- Keep the values: the echo levels and filter corners were calculated with them.
- **TIME_RTN is not a ground.** The echo circuit switches it. Keep both TIME nets off every ground.
- WET (audio) and TIME stay short and away from I2C, CLK_COUNT and the SEL lines.
- Pot parts: CTR 50 k linear, Bourns PTV09A-4 100 k log for BASS ([ADR-013](../decisions/ADR-013-panel-pots.md)).
  Bourns footprint `Potentiometer_Bourns_PTV09A-4_Single_Vertical_DatasheetPins` in `kicad/lib/fx-parts.pretty`
  (pin 1 = CCW end). KiCad's stock `Potentiometer_Bourns_PTV09A-1_Single_Vertical` has pins 1 and 3 mirrored: the
  knobs would turn backwards.
- 100 k linear instead of log for BASS would save 2.5 USD per board but bunches the bass change at one end of the
  travel: only after a try on a prototype.

## 4. Tempo sync

The control brick sets the delay through the brick's MCP4725 DAC while SYNC_OFF is low, and measures the PT2399's
clock on CLK_COUNT one brick at a time, through each brick's SEL (CLK_OFF) line. With SYNC_OFF high (or no control
brick) the TIME pot sets the delay.

## 5. Open

Extended parts to recount for v2 (PT2399 and its divider / logic parts). Simulation of the echo:
`kicad/echo/simulation`.
