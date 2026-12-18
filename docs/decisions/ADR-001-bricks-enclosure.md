# ADR-001: Bricks: effects as side-by-side modules

| Status | Date |
| --- | --- |
| Accepted | 16 Dec 2026 |

## Context

The first build was a stack of UNO shields: every effect board needed a cable to the control board for its pots
(with audio on it), the control board carried every effect's knobs from the start, and 8.5 mm between boards left no
room for case walls or parts taller than 6.5 mm.

## Options considered

| Option | For | Against |
| --- | --- | --- |
| A. Tower: vertical tiers, knobs on the front | smallest desk area (110 x 92 mm) | knobs face forward; front strip PCB at 90 degrees; 3 patch cables at the rear |
| **B. Bricks: side by side, knobs on top, plug into each other** | no cables, unlimited, cheapest start, simplest boards | connector alignment across printed parts; grounds across joints |
| C. Dock + cartridges with a backplane and CD4052 switches | most finished feel | dock longer than print beds; backplane over 100 mm; 4 slots; whole dock bought up front |

Full comparison with pictures: `attachments/enclosure-plan_2026-12-16.md`.

## Decision

Plan B, bricks. Each effect is a brick with its own knobs on top, plugged into the next through its side walls;
the control brick at the left, an end cap at the right. Effect brick 64 x 100 x 28 mm, at most 4 pots, 2 DIV
buttons and an LED.

## Consequences

- The brick connector carries the bus and the audio ([ICD-1](../interfaces/ICD-1-brick-connector.md)); the geometry
  is the brick standard ([ICD-2](../interfaces/ICD-2-brick-mechanics.md)).
- The two risks are tested on a test print before boards are ordered (OI-2).
- The echo v1 boards ordered 11 Dec 2026 stay on the UNO stack (bench only).
- The Arduino Nano chosen for the control brick in this decision was replaced by the RP2350B ([ADR-008](ADR-008-control-brick-rp2350b.md)).

## Records

`attachments/enclosure-plan_2026-12-16.md`, `attachments/enclosure-3-plans.png`, `attachments/enclosure-3-plans-wiring.png`, `attachments/enclosure-concept.png`
