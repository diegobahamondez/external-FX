# Open items

| Doc | Date |
| --- | --- |
| OI | 18 Dec 2026 |

Only **open** items. When one closes, delete it here and record the outcome where it belongs (requirement status,
design doc, ADR) and in the [changelog](CHANGELOG.md). IDs are never reused; numbers 1-24 are kept from the old list
in `stack-interface.md` so existing references still point to the right item (1, 5 and 7 were closed before).

**Needed by:** *Layout* = before or during the board layout; *Order* = before the JLCPCB order; *Bring-up* = on the
first boards; *Later* = after v1.

## Before the order

| ID | Board | Item | Needed by | Links |
| --- | --- | --- | --- | --- |
| OI-2 | all, case | Test print: two empty bricks with pegs, clip and the HCTL pair on scrap boards, twenty matings; a panel with one pot; the standalone left-wall cover and rear openings | Order | MECH-002, [test plan 2](verification/test-plan.md#2-test-print-before-ordering-boards) |
| OI-4 | end cap | Draw the end cap with its mounting; read the small-board charge in the JLCPCB calculator | Order | [design](design/end-cap.md) |
| OI-33 | effect bricks | Brick connector moved back (ICD-2 1.2, pin 1 at y = 10.00): check the front-right knob (43, 45.5) pot body and pins against the socket's inner pin row (x = 48.5, up to y = 40.48) on the first effect-brick layout | Layout | [ICD-2 4](interfaces/ICD-2-brick-mechanics.md#4-effect-brick-pcb-59-x-95) |
| OI-9 | all | Footprints drawn from datasheets (CTR R0902, both HCTL connectors, PJ-307, RCJ-01, AOTA inductor) load in KiCad but have not been through a board DRC; the brick board outlines with their keep-outs are still to draw | Layout | [ICD-2](interfaces/ICD-2-brick-mechanics.md) |
| OI-10 | control, DSP | Layouts of the control and DSP bricks (control-brick firmware 0.1 written: [control-firmware](design/control-firmware.md)) | Layout | [control](design/control-brick.md), [DSP](design/dsp-brick.md) |
| OI-12 | DSP | Standalone jacks at x = 18 / 31 behind the rear pots: clearance to the pot bodies (about 2 mm on paper); DC jack at x = 44 against the peg bosses | Layout | [DSP design 9](design/dsp-brick.md#9-layout-constraints) |
| OI-34 | control | Panel parts of [ADR-015](decisions/ADR-015-control-panel-knobs.md): K2-1102DP-S3SW-04 pin spacing against `Button_Switch_THT:SW_PUSH_6mm_H13mm` (datasheet); LED listings C2856645 / C2843889 / C598463 and 4 mm spacers; J8 sits between the standoff holes H4 / H6 (courtyards overlap, about 1.6 mm copper clearance): confirm with the module in hand (OI-30) | Layout | [control design 4](design/control-brick.md#4-controls) |
| OI-20 | control | Encoder EC11E bushing stands higher than the pot's 11.5 mm: lower it in a PCB cut-out, a shorter-bushing variant, or accept a few mm above the panel | Layout | [ICD-2 5](interfaces/ICD-2-brick-mechanics.md#5-control-brick-pcb-95-x-95) |
| OI-23 | control | Input diode SS14 (1 A) or SS34 (C8678, Basic, 3 A, same footprint) for about 0.7 A with five DSP bricks | Order | PWR-005 |
| OI-25 | control, DSP, PT | **Loop gain:** each 470 ohm output into the next 18 k input loses 0.22 dB; about -1.5 dB with 5 bricks into the mixer. Decide: stage-2 feedback 22.6 k on every brick, or accept | Order | AUD-005, [analyses 4](verification/analyses.md#4-loop-gain-through-a-full-stack) |
| OI-26 | control | **Mixer:** measure the Xone:43 return input impedance; confirm its Dry / Wet split law, whether the return follows the channel fader / crossfader, and that the send carries no return | Order (impedance), Bring-up (rest) | [ICD-4](interfaces/ICD-4-mixer.md), [test plan 5.5](verification/test-plan.md#5-stack-and-mixer) |
| OI-27 | control | PTC fuse on VIN against a mis-mate (suggested by the connector research, about 0.05 USD): decide | Order | [ADR-002](decisions/ADR-002-brick-connector.md) |
| OI-8 | all | Sourcing: HCTL socket had 246 pieces at LCSC (16 Dec 2026), buy with the first order; Bourns PTV09A-4020F-A104 LCSC number to confirm; CTR stock | Order | [manufacturing 3](manufacturing.md#3-part-choices) |
| OI-11 | all | Socket second source Hong Cheng HC-PM254-8.5H-2x13PW (C22373937): check row positions, body overhang, contact height against ICD-2 before buying | Order | [ICD-2 4](interfaces/ICD-2-brick-mechanics.md#4-effect-brick-pcb-59-x-95) |
| OI-17 | control, case | DC-005 body size; RCA LCSC numbers (C4992378 white, C4991691 red) and stock on the listings; case: rear-wall recess around each RCA barrel and the left-wall opening for the DC jack | Order | [ADR-010](decisions/ADR-010-control-brick-jacks.md) |
| OI-3 | case | Measure the CTR pot's bushing diameter (not on its drawing) for the panel hole | Order (case) | [ADR-013](decisions/ADR-013-panel-pots.md) |

## At bring-up

| ID | Board | Item | Needed by | Links |
| --- | --- | --- | --- | --- |
| OI-6 | control | Ladder values and the BTN filter (1 M || 10 nF), with debounce | Bring-up | BUS-005 |
| OI-13 | control, DSP | Standalone firmware behaviour: the DSP brick from its knobs with no I2C master; the control brick shows "no end cap" when LADDER floats | Bring-up | SYS-007, CTL-007 |
| OI-15 | DSP, control | Measure the ES8388 ADC -> DAC latency; confirm the address assignment and the button / effect messages ([ICD-3](interfaces/ICD-3-dsp-brick-i2c.md), still Proposed) with the control-brick firmware; J3 reachable from the rear wall; panel labels | Bring-up | DSP-003 |
| OI-18 | control | Master effect on one RP2350 core: emulated 41-55 % (hall); confirm on a Pico 2 with `firmware/bench-pico2/bench_pico2.uf2` | Now (Pico 2) | CTL-010 |
| OI-30 | control | Display module HS20S010B in hand, before the layout is frozen: hole spacing (57.2 x 30.2, the 30.2 measured off the drawing), hole diameter, module thickness on 7 mm standoffs, H5 against the encoder pin; on the bench: backlight brightness at about 30 mA from +3V3. Buy the modules with the first order (81 in stock on 18 Dec 2026) | Layout (holes), Bring-up (brightness) | [analyses 7](verification/analyses.md#7-display-module-fit-and-height), [ADR-014](decisions/ADR-014-display-module.md) |
| OI-21 | control | L78M05 dissipates about 0.73 W at about 110 mA (estimate): measure; if hot, a 12 V -> 5 V buck (Basic part, away from the audio) | Bring-up | [analyses 5](verification/analyses.md#5-power) |
| OI-22 | control | Crystal start-up with X322512MSB4SI / 33 pF (Raspberry Pi recommends ABM8-272-T3 / 15 pF); GPIO current from the 5 V pull-ups during power-up | Bring-up | [control design 2](design/control-brick.md#2-processor-rp2350b-u8) |
| OI-31 | control, PT | CLK_COUNT edges with R13 2.2 k: scope the line at the control brick with a PT2399 brick at its shortest delay and a full stack (rising edge well inside the 0.36 us high time); count matches the clock | Bring-up | [firmware 3](design/control-firmware.md#3-bus-master-bus-004-bus-005-ctl-003) |
| OI-32 | control, DSP | ICD-3 has no effect count: propose register 0x0B = number of effects (ICD-3 0.3) for the control brick's Bricks menu; confirm TAP / encoder switching AUTO off on the panel | Bring-up | [firmware 8](design/control-firmware.md#8-open-points) |
| OI-24 | control, DSP | AMS1117-3.3 with ceramic output capacitors only: scope +3V3 for oscillation; add a small tantalum or series resistance if it rings | Bring-up | [test plan 3.2](verification/test-plan.md#3-control-brick-bring-up) |

## Later (after v1)

| ID | Board | Item | Needed by | Links |
| --- | --- | --- | --- | --- |
| OI-14 | all | More than 5 effect bricks: 2x15 connector or one MCU per brick | Later | [ADR-004](decisions/ADR-004-position-sel-and-ladder.md) |
| OI-16 | - | Distortion / bitcrusher and phaser / flanger: own boards or DSP-brick firmware | Later | [product requirements 7](product-requirements.md#7-roadmap-after-v1) |

## Housekeeping (low priority)

| ID | Item |
| --- | --- |
| OI-28 | Code comments (`firmware/dsp-brick`, `firmware/bench-pico2`, `docs/tools`) and schematic notes (`kicad/control`, `kicad/reverb`) still cite `docs/stack-interface.md` section numbers. The stub at that path maps them; update each when the file is next edited |
| OI-29 | Symbol `Arduino_Nano_5V_in` in `kicad/lib/fx-parts.kicad_sym` is unused since the RP2350B: remove or mark obsolete |
