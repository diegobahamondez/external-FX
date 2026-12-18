# ADR-012: Manufacturing: JLCPCB Economic PCBA, SMD only

| Status | Date |
| --- | --- |
| Accepted | 16 Dec 2026 |

## Context

Lowest total cost for a few units of each board.

## Options considered

- Economic PCBA, top side, SMD only, through hole by hand: cheapest.
- Standard PCBA: higher setup, stencil and per-part fees.
- JLCPCB through-hole soldering: 3.58 USD per order + per joint.

## Decision

JLCPCB makes the PCBs and assembles only the SMD parts, Economic PCBA, top side; Basic and Preferred Extended parts
first; everything through hole is hand-soldered. Every board 100 x 100 mm or less, no panels or V-cuts.

## Consequences

Rules, part table and costs: [manufacturing](../manufacturing.md). Each Extended part must be justified there.
