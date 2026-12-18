# ADR-006: Grounds: one A GND / D GND join per brick

| Status | Date |
| --- | --- |
| Accepted | 16 Dec 2026 |

## Context

Audio ground (A GND) and digital ground (D GND) both run through every joint. Plan B first proposed keeping them
apart up to the control brick.

## Options considered

- One join only, on the control brick: not workable for a brick with a codec.
- **One join per brick, at its codec or clock logic, as the echo v1's NT1.**

## Decision

Every brick joins its A GND and D GND at one point of its own. The row has one ground, carried on separate pins:
audio return on 2, 4, 6, 8; power and logic return on 9, 10, 13, 16.

## Consequences

Net tie NT1: at the codec on the DSP brick, at the jacks on the control brick, at the clock logic on PT2399 bricks.
