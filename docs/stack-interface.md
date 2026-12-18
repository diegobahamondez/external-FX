# stack-interface.md: moved

On 18 Dec 2026 this single contract was split into the documents of [docs/README.md](README.md). Its full text as of
that date is kept unchanged in `old/docs/stack-interface_2026-12-18.md`. Code comments and schematic notes that cite
"stack-interface.md section N" or "open item N" resolve through this table.

| Old section | Now in |
| --- | --- |
| Intro, 1 The brick system | [system-architecture.md](system-architecture.md), [ICD-2 section 2](interfaces/ICD-2-brick-mechanics.md#2-the-stack), [ADR-001](decisions/ADR-001-bricks-enclosure.md) |
| 1a Brick geometry: heights, effect brick | [ICD-2 sections 1-4](interfaces/ICD-2-brick-mechanics.md) |
| 1a Control brick zones | [ICD-2 section 5](interfaces/ICD-2-brick-mechanics.md#5-control-brick-pcb-95-x-95), [control brick design 10](design/control-brick.md#10-layout-constraints) |
| 1a End cap | [end cap design](design/end-cap.md), [ICD-2 section 6](interfaces/ICD-2-brick-mechanics.md#6-end-cap-pcb-13-x-40), [ADR-011](decisions/ADR-011-end-cap-pcb.md) |
| 1b Every board works standalone | [ADR-003](decisions/ADR-003-standalone.md), [ICD-1 section 8](interfaces/ICD-1-brick-connector.md#8-safe-defaults-with-no-bus-standalone-rule), [ICD-2 section 7](interfaces/ICD-2-brick-mechanics.md#7-standalone-case-variant) |
| 2 Brick connector (pinout, SEL, ladder, I2C, power, grounds) | [ICD-1](interfaces/ICD-1-brick-connector.md); stack-size limits in [analyses 2](verification/analyses.md#2-ladder-and-stack-size) |
| 3 Knobs on each brick | [ICD-2 section 4](interfaces/ICD-2-brick-mechanics.md#4-effect-brick-pcb-59-x-95), knob functions in each board's design |
| 3 Panel pots | [ADR-013](decisions/ADR-013-panel-pots.md), echo / delay pot wiring in [PT2399 bricks](design/pt2399-bricks.md#3-pots-values-and-wiring-from-the-echo-v1-still-valid) |
| 4 Audio | [system-architecture 3](system-architecture.md#3-audio), [ICD-1 section 3](interfaces/ICD-1-brick-connector.md#3-audio-pins-1-8), [ICD-4](interfaces/ICD-4-mixer.md) |
| 5 Control brick (all subsections) | [design/control-brick.md](design/control-brick.md) |
| 6 Reverb brick | [design/dsp-brick.md](design/dsp-brick.md) |
| 6a The reprogrammable DSP brick | [design/dsp-brick.md](design/dsp-brick.md), [ADR-007](decisions/ADR-007-dsp-brick-rp2040.md), [ICD-3](interfaces/ICD-3-dsp-brick-i2c.md) |
| 7 Echo and delay bricks | [design/pt2399-bricks.md](design/pt2399-bricks.md) |
| 8 Future bricks | [product requirements 7](product-requirements.md#7-roadmap-after-v1), DAC addresses in [ICD-1 section 7](interfaces/ICD-1-brick-connector.md#7-i2c-address-map) |
| 9 Manufacturing and cost | [manufacturing.md](manufacturing.md), [ADR-012](decisions/ADR-012-manufacturing-jlcpcb.md) |
| 10 Prototyping with a Pico 2 | [test plan 1](verification/test-plan.md#1-prototyping-with-a-raspberry-pi-pico-2) |
| 11 Open items (numbers kept) | [open-items.md](open-items.md) as OI-n; item 18 results in [analyses 6](verification/analyses.md#6-master-effect-on-one-rp2350-core); item 19 (display tail) closed: the display became a module ([ADR-014](decisions/ADR-014-display-module.md)), its fit is OI-30 |
| Appendix: echo v1 as built | `old/docs/echo-v1-uno-stack.md` |
