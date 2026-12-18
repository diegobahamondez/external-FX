# ADR-010: Four RCA jacks on the control brick, DC jack on the left wall

| Status | Date |
| --- | --- |
| Accepted | 17 Dec 2026 |

## Context

The Xone:43's X:FX send and return are RCA. The control brick first had two 3.5 mm stereo jacks and the DC jack at
the rear.

## Options considered

- 3.5 mm stereo jacks (PJ-307): need adapter cables.
- **Four RCA jacks (RCJ-013 white / RCJ-012 red)**: direct cables; too tall for the 9.5 mm above the PCB.

## Decision

Four RCA jacks hanging under the PCB at the rear wall, x 35 / 49 / 64 / 78. The DC jack moves to the left wall (with
it at the rear the four jacks were about 2 mm short of room). One job per wall: rear = audio and SWD, left = power,
right = brick socket.

## Consequences

- About +6 USD per control brick.
- Rear-wall recesses around the barrels; LCSC numbers and stock to confirm (OI-17).
