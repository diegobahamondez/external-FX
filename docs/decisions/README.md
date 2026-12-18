# Decision log (ADRs)

One page per decision: context, options considered, decision, consequences. A decision is never edited after it is
accepted; a later decision supersedes it and both link to each other. Records of the research behind a decision are
in `attachments/`.

| ADR | Decision | Date |
| --- | --- | --- |
| [ADR-001](ADR-001-bricks-enclosure.md) | Bricks: effects as side-by-side modules | 16 Dec 2026 |
| [ADR-002](ADR-002-brick-connector.md) | Brick connector: HCTL 2x13 2.54 mm, header left, socket right | 16 Dec 2026 |
| [ADR-003](ADR-003-standalone.md) | Every board works standalone or as a brick | 16 Dec 2026 |
| [ADR-004](ADR-004-position-sel-and-ladder.md) | Brick position by shifting SEL lines and a resistor ladder | 16 Dec 2026 |
| [ADR-005](ADR-005-analog-dry-path.md) | Analog dry path: out = in - wet | 16 Dec 2026 |
| [ADR-006](ADR-006-grounds.md) | Grounds: one A GND / D GND join per brick | 16 Dec 2026 |
| [ADR-007](ADR-007-dsp-brick-rp2040.md) | Reverb as a reprogrammable DSP brick on an RP2040 | 16 Dec 2026 |
| [ADR-008](ADR-008-control-brick-rp2350b.md) | Control brick on an RP2350B with its own master effect | 17 Dec 2026 |
| [ADR-009](ADR-009-display.md) | 2.0 in colour IPS display (superseded by ADR-014) | 17 Dec 2026 |
| [ADR-010](ADR-010-control-brick-jacks.md) | Four RCA jacks on the control brick, DC jack on the left wall | 17 Dec 2026 |
| [ADR-011](ADR-011-end-cap-pcb.md) | End cap as its own bare through-hole PCB | 18 Dec 2026 |
| [ADR-012](ADR-012-manufacturing-jlcpcb.md) | Manufacturing: JLCPCB Economic PCBA, SMD only | 16 Dec 2026 |
| [ADR-013](ADR-013-panel-pots.md) | Panel pots: CTR 9 mm linear, Bourns PTV09A-4 log | 16 Dec 2026 |
| [ADR-014](ADR-014-display-module.md) | Display as a module on its own PCB (HS20S010B), screwed down | 18 Dec 2026 |
| [ADR-015](ADR-015-control-panel-knobs.md) | Control brick panel with three knobs; its SMD parts on the bottom side | 18 Dec 2026 |
