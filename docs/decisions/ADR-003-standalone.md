# ADR-003: Every board works standalone or as a brick

| Status | Date |
| --- | --- |
| Accepted | 16 Dec 2026 |

## Context

An effect should be usable without the control brick (bench, a single effect in the loop), without a second PCB
design.

## Options considered

- Separate standalone boards: more designs, more fees.
- **Same PCB, different hand-soldered parts.**

## Decision

Same PCB. Brick build: the two brick connectors. Standalone build: 3.5 mm FX IN / FX OUT jacks (PJ-307) and a DC
jack, wired in parallel with the brick connector. The SS14 is assembled on every board (diode-OR). BPM features are
optional. Default build = brick: standalone-only parts are DNP, boxed "STANDALONE ONLY - leave empty for a brick"
on the schematic, field `Build = standalone only`, silkscreen outline "STANDALONE".

## Consequences

- Every bus input needs a safe default ([ICD-1](../interfaces/ICD-1-brick-connector.md#8-safe-defaults-with-no-bus-standalone-rule)).
- The case needs a variant with rear openings and a left-wall cover ([ICD-2](../interfaces/ICD-2-brick-mechanics.md#7-standalone-case-variant)).
- DIV- / DIV+ may get a brick's own function standalone (the DSP brick uses them for effect select).
- The control brick is standalone with just the end cap (BPM meter / tap tempo).
