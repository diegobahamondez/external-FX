# Requirements

| Doc | Revision | Status | Date |
| --- | --- | --- | --- |
| REQ | 1.0 | Agreed except where marked Proposed | 18 Dec 2026 |

What the system and each board must do, as testable statements. The product need behind them is in
[product requirements](product-requirements.md); how each is met is in `design/`; how each is checked is in
[verification](verification/test-plan.md).

- **ID:** area prefix and number. IDs are never reused; a dropped requirement stays with status *Deleted*.
- **Verification:** **T** test, **A** analysis, **I** inspection, **D** demonstration.
- **Status:** *Agreed* (decided, date in the source), *Proposed* (to confirm), *Met (A)* (shown by analysis, still to
  test), *Verified* (passed on hardware, with the test record).

## SYS: the system

| ID | Requirement | Ver. | Status | Source |
| --- | --- | --- | --- | --- |
| SYS-001 | The stack shall connect to the Xone:43 X:FX send / return (stereo, unbalanced, RCA, 0 dBu nominal) through the control brick only. | I | Agreed | [ICD-4](interfaces/ICD-4-mixer.md) |
| SYS-002 | A stack shall be one control brick, 0 to 5 effect bricks in any order, and one end cap; the effect order shall be the brick order. | D | Agreed | [ADR-001](decisions/ADR-001-bricks-enclosure.md), [ADR-004](decisions/ADR-004-position-sel-and-ladder.md) |
| SYS-003 | Bricks shall connect without cables, through the brick connector. | I | Agreed | [ICD-1](interfaces/ICD-1-brick-connector.md) |
| SYS-004 | The stack shall run from one 12 V regulated DC supply plugged into the control brick. | I | Agreed | ICD-1 4 |
| SYS-005 | Bricks are not hot-pluggable: the stack is switched off before a brick is added or removed. The user notes and the panel shall say so. | I | Agreed | [ADR-002](decisions/ADR-002-brick-connector.md) |
| SYS-006 | Every board shall work standalone or as a brick from the same PCB, differing only in hand-soldered parts. | D | Agreed | [ADR-003](decisions/ADR-003-standalone.md) |
| SYS-007 | Every effect shall work from its own knobs without a control brick; tempo features are optional. | D | Agreed | ADR-003 |
| SYS-008 | A stack may hold one PT2399 brick of each type and up to 5 DSP bricks. | A | Agreed | ICD-1 7 |
| SYS-009 | With no effect brick (control brick + end cap), audio shall pass from FX IN to FX OUT unchanged. | T | Agreed | ICD-1 3 |

## AUD: audio

| ID | Requirement | Ver. | Status | Source |
| --- | --- | --- | --- | --- |
| AUD-001 | Audio between boards shall be line level (about 0 dBu), AC coupled, stereo, on brick connector pins 1-8 only. | I | Agreed | ICD-1 3 |
| AUD-002 | Every effect brick input shall be 10 k or more and every output 470 ohm per channel. | I | Agreed (18 k as built) | ICD-1 3 |
| AUD-003 | Every effect brick shall pass its input at 0 dB, not inverted, 50 Hz-20 kHz, within 0.1 dB and 7 degrees at 20 Hz, and add its effect on top. | T | Met (A) | [ADR-005](decisions/ADR-005-analog-dry-path.md), [analyses 3](verification/analyses.md#3-audio-path) |
| AUD-004 | Audio stages shall not clip below +10 dBu. | A | Met (A): +10.8 dBu | analyses 3 |
| AUD-005 | The loop gain from FX IN to FX OUT, with 0-5 effect bricks and into the mixer's return, shall be 0 dB +-0.5 dB, 50 Hz-20 kHz, not inverted. | T | **Proposed** (calculated -1.5 dB with 5 bricks: OI-25) | [ICD-4](interfaces/ICD-4-mixer.md), [analyses 4](verification/analyses.md#4-loop-gain-through-a-full-stack) |
| AUD-006 | If the firmware or the codec of a brick fails, its dry signal shall still pass at unity. | T | Agreed | ADR-005 |
| AUD-007 | The control brick's FX OUT shall pass the dry at unity with its codec unpowered. | T | Agreed | ADR-005 |

## PWR: power

| ID | Requirement | Ver. | Status | Source |
| --- | --- | --- | --- | --- |
| PWR-001 | Input: 12 V regulated, centre positive, DC-005 jack; never above 12 V. | I | Agreed | ICD-1 4 |
| PWR-002 | Every board with a DC input shall block reverse polarity with a Schottky diode; a standalone-built brick in a stack shall not back-feed (diode-OR). | T | Agreed | ICD-1 4, 8 |
| PWR-003 | Every brick shall make its own 5 V and 3.3 V from VIN. | I | Agreed | ICD-1 4 |
| PWR-004 | The control brick shall supply +5V_REF to the bus, 50 mA max. | A | Agreed | ICD-1 4 |
| PWR-005 | The control brick's input diode shall carry a full stack (about 0.7 A with 5 DSP bricks) with margin. | A | Open: SS14 or SS34, OI-23 | [analyses 5](verification/analyses.md#5-power) |

## BUS: brick bus

| ID | Requirement | Ver. | Status | Source |
| --- | --- | --- | --- | --- |
| BUS-001 | Every brick shall implement the brick connector pinout, levels and pull-up rules of ICD-1. | I | Agreed | ICD-1 |
| BUS-002 | Every bus input on an effect brick shall have a pull resistor or firmware default giving free-running operation with nothing connected. | T | Agreed | ICD-1 8 |
| BUS-003 | Brick firmware shall wait for the control brick's I2C but never require it. | D | Agreed | ICD-1 8 |
| BUS-004 | The control brick shall find each brick's position without jumpers, up to 5 positions, and assign DSP brick addresses by position. | D | Agreed | ICD-1 6, [ICD-3](interfaces/ICD-3-dsp-brick-i2c.md) |
| BUS-005 | The control brick shall read the brick count and the pressed DIV button (one at a time) from LADDER / BTN, with readings at least 50 ADC counts apart for 1-5 bricks. | A, T | Met (A), test OI-6 | [analyses 2](verification/analyses.md#2-ladder-and-stack-size) |

## MECH: mechanics

| ID | Requirement | Ver. | Status | Source |
| --- | --- | --- | --- | --- |
| MECH-001 | Bodies and PCBs shall follow ICD-2: effect brick 64 x 100 x 28 mm (PCB 59 x 95), control brick 100 x 100 x 28 (95 x 95), end cap 18 x 100 x 28 (13 x 46). | I | Agreed | [ICD-2](interfaces/ICD-2-brick-mechanics.md) |
| MECH-002 | The alignment pegs shall centre a brick before any connector pin touches. | T | Agreed, test OI-2 | ICD-2 4 |
| MECH-003 | Top-side parts shall be 8.5 mm high at most (panel controls excepted); below the PCB only 2 mm leads, except the control brick's jacks (12 mm) and its SMD parts (6 mm). | I | Agreed | ICD-2 3, 5 |
| MECH-004 | An effect brick shall have at most 4 pots, 2 DIV buttons and 1 LED, at the ICD-2 positions, controls on the top face. | I | Agreed | ICD-2 4 |
| MECH-005 | Printed parts shall be PETG and each shall fit any common printer. | I | Agreed | ICD-2 2 |
| MECH-006 | A standalone body variant shall have rear openings and a left-wall cover that covers the header pins. | I | Agreed | ICD-2 7 |

## CTL: control brick

| ID | Requirement | Ver. | Status | Source |
| --- | --- | --- | --- | --- |
| CTL-001 | The control brick shall detect the tempo from FX IN, before any effect, without loading the send (100 k per channel). | T | Agreed | [design 7](design/control-brick.md#7-bpm-detection) |
| CTL-002 | TAP shall set the tempo and override the detected tempo. AUTO shall switch detection on and off. | D | Agreed | design 1 |
| CTL-003 | SYNC shall switch tempo sync on and off for all bricks together (SYNC_OFF). | D | Agreed | design 1 |
| CTL-004 | Detection shall lock within 8 beats on 4/4 music at 0 dBu, 80-180 BPM, in the selected one-octave detect range. | D | **Proposed** (host test on synthetic music: 3.2-6.3 beats) | [firmware 2](design/control-firmware.md#2-tempo-ctl-001-ctl-002-ctl-004-ctl-005) |
| CTL-005 | With nothing at the send, the control brick shall hold the last tempo, and lock again within a few beats when audio returns. | D | Agreed | design 1 |
| CTL-006 | The display shall show the BPM, the bricks in the stack, a brick's division after a DIV press, DSP effect names and the menus. | D | Agreed | design 1 |
| CTL-007 | Without an end cap the display shall show "no end cap" (proposed: within 1 s). | T | Agreed; timing Proposed | design 1 |
| CTL-008 | The encoder shall set the master effect's beat division and move through the menus, its push shall switch the master effect and confirm, and with TAP held it shall nudge the tempo. | D | Agreed | design 1, [ADR-015](decisions/ADR-015-control-panel-knobs.md) |
| CTL-009 | A tempo-synced master effect (echo-out, filter, beat repeat, reverb) shall act between RET and FX OUT, as out = in - wet. | D | Agreed | design 6 |
| CTL-010 | The master effect shall run on one RP2350 core with margin (heaviest effect under about 70 % including uncertainty). | A, T | Met (A): 41-55 %, test OI-18 | [analyses 6](verification/analyses.md#6-master-effect-on-one-rp2350-core) |
| CTL-011 | RET input impedance 18 k and FX OUT 470 ohm, as an effect brick. | I | Agreed | design 6 |
| CTL-012 | The firmware shall be updatable by SWD from the rear wall without opening the brick. | D | Agreed | design 2 |
| CTL-013 | LEDs shall show BEAT, SYNC, AUTO and POWER. | D | Agreed | design 4 |
| CTL-014 | Three knobs shall set the master effect's level, feedback or decay, and tone live, without a menu. | D | Agreed | [ADR-015](decisions/ADR-015-control-panel-knobs.md) |

## DSP: DSP brick

| ID | Requirement | Ver. | Status | Source |
| --- | --- | --- | --- | --- |
| DSP-001 | One firmware shall hold every effect; the effect shall be chosen on the panel (DIV buttons) and kept through power-off. | D | Agreed | [design](design/dsp-brick.md), [ADR-007](decisions/ADR-007-dsp-brick-rp2040.md) |
| DSP-002 | Standalone, the brick shall run from its knobs and show the effect number by LED blink code. | D | Agreed | design 1 |
| DSP-003 | In a stack the brick shall answer the ICD-3 protocol: address by position, DIV events, effect names, tempo. | T | Agreed (protocol Proposed) | ICD-3 |
| DSP-004 | The firmware shall be updatable by SWD from the rear wall without opening the brick. | D | Agreed | design 7 |
| DSP-005 | A wet equal to the dry shall be possible up to +9 dBu output. | A | Met (A) | analyses 3 |
| DSP-006 | The codec feed shall add no L-R crosstalk (divider to GNDA). | A, T | Met (A) | analyses 3 |

## PT: echo and delay bricks

| ID | Requirement | Ver. | Status | Source |
| --- | --- | --- | --- | --- |
| PT-001 | SEL1 shall act as CLK_OFF, with a pull-down so the clock divider runs free with no control brick. | T | Agreed | [design](design/pt2399-bricks.md) |
| PT-002 | The delay shall be settable through an MCP4725 DAC at the brick type's address (echo 0x62, delay 0x63) while SYNC_OFF is low, and by the TIME pot otherwise. | T | Agreed | design 4 |
| PT-003 | DIV- / DIV+ shall be read on the BTN ladder. | T | Agreed | ICD-1 6 |

## CAP: end cap

| ID | Requirement | Ver. | Status | Source |
| --- | --- | --- | --- | --- |
| CAP-001 | The end cap shall join CHAIN_L to RET_L, CHAIN_R to RET_R and LADDER to D GND, with no components. | I | Agreed | [design](design/end-cap.md) |
| CAP-002 | The end cap shall be a bare through-hole PCB with no assembly. | I | Agreed | [ADR-011](decisions/ADR-011-end-cap-pcb.md) |

## MFG: manufacturing

| ID | Requirement | Ver. | Status | Source |
| --- | --- | --- | --- | --- |
| MFG-001 | Boards shall be made for JLCPCB Economic PCBA, SMD on one side only (top, or bottom on the control brick), Basic / Preferred parts first; every Extended part justified. | I | Agreed | [manufacturing](manufacturing.md), [ADR-015](decisions/ADR-015-control-panel-knobs.md) |
| MFG-002 | Every PCB shall be 100 x 100 mm or less, 2 layers, 0.2 mm track / gap, via 0.3 / 0.6 mm or larger; no panels or V-cuts. | I | Agreed | manufacturing 1 |
| MFG-003 | Standalone-only parts shall be DNP, boxed on the schematic, field `Build = standalone only`, outlined STANDALONE on the silkscreen. | I | Agreed | manufacturing 1 |
