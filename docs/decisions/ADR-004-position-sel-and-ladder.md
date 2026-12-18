# ADR-004: Brick position by shifting SEL lines and a resistor ladder

| Status | Date |
| --- | --- |
| Accepted | 16 Dec 2026 |

## Context

The control brick must address each brick, know how many there are, and read their DIV buttons, in any order,
without jumpers and with no MCU required on a PT2399 brick.

## Options considered

- Jumpers per brick: error-prone.
- **SEL lines that shift by one pin per brick + a ladder of two equal resistors per brick.**
- A small MCU in every brick, positions from the ladder, addresses over I2C: no SEL lines, but the PT2399 bricks
  would need an MCU for CLK_OFF.

## Decision

Five SEL lines that shift by one per brick; LADDER from the control brick through 1 k + 1 k per brick to D GND in
the end cap; DIV buttons tap the ladder onto BTN. Sense resistor 4.7 k fed from +3V3, the ADC reference
(ratiometric, design review 16 Dec 2026). BTN filter 1 M || 10 nF (10 ms).

## Consequences

- **5 effect bricks at most** (the SEL lines). To go further: a 2x15 connector (SEL6, SEL7) or one MCU per brick; not
  planned for v1.
- Margins checked by analysis for 1-5 bricks ([analyses](../verification/analyses.md#2-ladder-and-stack-size));
  to confirm on the prototype with debounce (OI-6).
- 100 nF on BTN (100 ms) was rejected: the released level slid through the lower buttons' windows and could read as
  phantom presses. A 5 V-fed sense resistor was rejected: a 4 % regulator difference moved the 5-brick reading by 28
  counts against a 52-count gap.
- DSP bricks keep the ladder resistors but report their buttons over I2C.
