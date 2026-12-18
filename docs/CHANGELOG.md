# Changelog

Dated changes to the design and its documents, newest first. Decisions with alternatives have an ADR; this file
records what changed and where. Board revisions: **Rev A** = the first JLCPCB order of a board (tag it in git).

## 18 Dec 2026

- **Control brick panel with three knobs; its SMD parts on the bottom side**
  ([ADR-015](decisions/ADR-015-control-panel-knobs.md)). ICD-2 1.3: knobs LEVEL / FEEDBACK-DECAY / TONE at
  (14 / 34 / 54, 15), TAP (75, 15), SYNC / AUTO (20 / 42, 35) with 3 mm LEDs beside them, POWER (66, 35), BEAT above
  TAP; display module 12 mm to the left (x 2.5-65.7), J8 at x = 4.5, standoffs H4-H7 moved; encoder (BEAT, menu) at
  (80, 66). Requirements: MFG-001 "SMD on one side", MECH-003, CTL-008 reworded, CTL-014 new. Control schematic
  rev 0.6: RV1-RV3 50 k (CTR R0902, as the effect bricks) from +3V3 to GND, wipers to GPIO43-45 (ADC3-5) with
  C72-C74 100 nF; SW1-SW3 K2-1102DP-S3SW-04 (THT, 6 x 6 x 13); D2-D5 3 mm THT LEDs. Board: panel parts, J8 and
  H4-H7 at their new places, every SMD footprint flipped to the bottom (placement still to do). Firmware: the knobs
  set the master effect live (read at about 42 Hz, smoothed, hysteresis; not saved), encoder turn = division,
  push + turn = effect, click = on / off, TAP held + turn = tempo nudge. OI-34 opened (switch pin spacing, LED
  listings, J8 between H4 / H6).
- **CLK_COUNT pull-up 2.2 k** (ICD-1 1.1, control schematic rev 0.5): R13 10 k -> 2.2 k (C4190, the part of R39 / R40).
  A PT2399 brick's /16 clock reaches about 1.4 MHz at its shortest delay; with 10 k the rising edge would cross
  the input threshold within the 0.36 us high time only below about 70 pF of bus capacitance, close to a full
  stack's. The brick's driver now sinks 2.3 mA. OI-31 is a bring-up check only.
- **ICD-2 1.2, brick connector 6.53 mm further back on every brick** (pin 1 at y = 10.00, connector y 8.5-41.9) so
  the control brick has an M3 hole in each corner, the front-right one at (91, 4); end cap PCB 13 x 46. Control
  brick: TAP / SYNC / AUTO in one row at y = 15 under the display with each LED above its button, POWER LED at
  (6, 25), encoder at (70, 20) (front-right, clear of H5), bus parts to x 60-82, y 30-46. Control schematic: H8 (M3)
  added. Control PCB started (`kicad/control/control.kicad_pcb`): outline, all footprints, the fixed parts placed.
  OI-33 opened (effect-brick front knob against the socket). DC jack 5 mm back (centre y = 35): its pins 7 mm from
  the LED row instead of 2 mm.
- **Control-brick firmware 0.1** (`firmware/control-brick`, [design](design/control-firmware.md)): core 1 runs the
  master effect (ECHO, FILTER sweep, beat REPEAT, REVERB) on the DSP brick's engine; core 0 the BPM detector, tap /
  nudge tempo, bus master (ICD-3 address assignment, PT2399 delay servo on CLK_COUNT, BTN ladder), display and
  menus. Builds for the RP2350B; host tests pass; not on hardware. CTL-004 reworded to a one-octave detect range
  (still Proposed). OI-31 (CLK_COUNT pull-up speed) and OI-32 (ICD-3 effect count) opened.
- Shared DSP code: `dsp/fx_engine.c` takes its core lock with the SDK's `spin_*_unsafe()` calls (works with the
  RP2350's software spinlocks); the note divisions moved from `dsp/fx_table.c` to `dsp/fx_common.c` so each
  firmware lists its own effects. The DSP brick firmware now builds with the Arm toolchain too.
- **Display as a module on its own PCB** ([ADR-014](decisions/ADR-014-display-module.md), supersedes ADR-009): the
  HS20S010B (C5329586) replaces the bare HS20HS072RX panel and its FH34SRJ ZIF, so the first boards work without a
  case. ICD-2 1.1: module position, header J8 and standoff holes H4-H7, lid window only. Control schematic rev 0.4:
  J8 is a 1 x 10 2.54 mm header (module pin order), DISP_BL from GPIO24 straight to BLK; Q1, R65, R66, R67 removed;
  H4-H7 added. One Extended part fewer; +3V3 now carries the backlight (about 30 mA), +5V about 110 mA. OI-19 closed
  (no tail), OI-30 opened (module in hand, brightness). Analyses 7 now covers the module's fit and height.
- **Documentation restructured** to requirements / interfaces / design / decisions / verification. Nothing was
  dropped: `docs/stack-interface.md` is now a map from its old sections to the new files; its full text as of
  this date is kept in `old/docs/stack-interface_2026-12-18.md`. The echo v1 UNO-stack appendix moved to
  `old/docs/echo-v1-uno-stack.md`, `docs/enclosure-plan.md` and `docs/connector-research.md` to
  `docs/decisions/attachments/`, `firmware/dsp-brick/PROTOCOL.md` to `docs/interfaces/ICD-3-dsp-brick-i2c.md`,
  `docs/bench-and-tail` into `docs/verification/analyses.md`, `docs/control-panel-plan.png` (UNO-era) to `old/docs`.
- New: ICD-4 mixer interface (Xone:43 X:FX behaviour from its user guide); loop-gain analysis (about -0.22 dB per
  brick joint); requirement AUD-005 and open items OI-25 to OI-29.
- Clarified: TS-1187A switches and 0805 LEDs are SMD and assembled by JLCPCB (the old hand-soldered list named
  them). ICD-3 no longer refers to the Arduino Nano.
- End cap: its own bare through-hole PCB in the same cart, no break-off or V-cut ([ADR-011](decisions/ADR-011-end-cap-pcb.md)).

## 17 Dec 2026

- Control brick redesigned ([ADR-008](decisions/ADR-008-control-brick-rp2350b.md)): RP2350B instead of the Arduino
  Nano; 2.0 in IPS display instead of the TM1637 ([ADR-009](decisions/ADR-009-display.md)); encoder with push
  instead of the TEMPO pot; ES8388 master effect between RET and FX OUT. Schematic rev 0.3, ERC clean.
- BPM detector moved to +3V3; ladder sense resistor fed from +3V3 (the RP2350B's ADC reference).
- Four RCA jacks under the PCB at the rear wall, DC jack to the left wall ([ADR-010](decisions/ADR-010-control-brick-jacks.md)).
- Display ZIF J8 moved left of the panel (tail leaves a short edge).
- Master effect emulated: hall reverb 41-55 % of one core; `firmware/bench-pico2` fixed for the RP2350's software
  spinlocks.

## 16 Dec 2026

- Bricks chosen over a tower or a dock ([ADR-001](decisions/ADR-001-bricks-enclosure.md)); brick standard v0.1,
  then v0.2.
- Brick connector 2x13; genders swapped to header left, socket right, alignment pegs added, no hot-plugging
  ([ADR-002](decisions/ADR-002-brick-connector.md)).
- Every board standalone or brick ([ADR-003](decisions/ADR-003-standalone.md)); SEL lines and ladder
  ([ADR-004](decisions/ADR-004-position-sel-and-ladder.md)); one ground join per brick ([ADR-006](decisions/ADR-006-grounds.md)).
- Reverb brick: RP2040 + ES8388, then a reprogrammable DSP brick, SWD only ([ADR-007](decisions/ADR-007-dsp-brick-rp2040.md));
  schematic with the standalone option, ERC clean. Design review: codec divider to GNDA (L-R crosstalk), wet input
  10 k (x 2.2) instead of 22 k, BTN filter 10 nF, ratiometric ladder.
- Control brick audio jacks changed to four RCA ([ADR-010](decisions/ADR-010-control-brick-jacks.md)).
- Panel pots: CTR linear, Bourns log ([ADR-013](decisions/ADR-013-panel-pots.md)). JLCPCB rules
  ([ADR-012](decisions/ADR-012-manufacturing-jlcpcb.md)).
- DSP brick firmware started (`firmware/dsp-brick`), tested on the PC.

## 13-14 Dec 2026

- Superseded files moved to `old/` (see `old/README.md`). Echo v1 UNO-stack interface written (now
  `old/docs/echo-v1-uno-stack.md`).

## 11 Dec 2026

- Echo v1 (PT2399, UNO shield) ordered. Bench use only; not a brick.
