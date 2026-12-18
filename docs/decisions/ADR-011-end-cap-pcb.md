# ADR-011: End cap as its own bare through-hole PCB

| Status | Date |
| --- | --- |
| Accepted | 18 Dec 2026 |

## Context

The end cap needs only a header and three traces.

## Options considered

- Break-off or V-cut part of another board: V-cut forces Standard PCBA on the board it is cut from (setup 25.56 USD,
  stencil 8.21 USD, 1.53 USD for each of the control brick's 43 unique SMD parts: about 78 USD more than Economic),
  plus the panel fees and the V-cut surcharge.
- **Its own bare PCB, through hole only, in the same cart.**

## Decision

Its own 13 x 40 mm bare PCB, no SMD parts, no assembly, ordered with the bricks. (13 x 46 mm since ICD-2 1.2, 18 Dec
2026: the brick connector moved 6.53 mm back.)

## Consequences

JLCPCB's small-board charge applies (under 3 cm) plus about 0.05 USD per board for deburring. To draw (OI-4).
