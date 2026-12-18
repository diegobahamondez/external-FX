# ADR-008: Control brick on an RP2350B with its own master effect

| Status | Date |
| --- | --- |
| Accepted | 17 Dec 2026 |

## Context

The control brick was first an Arduino Nano with a TM1637 4-digit display and a TEMPO pot. Menus, effect names and
a master effect at the end of the chain did not fit a 2 KB ATmega with 5 V logic.

## Options considered

- Arduino Nano clone (ADR-001 at the time): cheap, but 2 KB RAM, no DSP, level shifters for 3.3 V displays.
- **RP2350B**: 48 GPIO, 2 x Cortex-M33 at 150 MHz with DSP / FPU, 520 KB SRAM, 5 V-tolerant GPIO0-39.

## Decision

RP2350B (C42415655). One core runs a master effect (ES8388 + the DSP brick's NE5532 stage between RET and FX OUT),
the other the display, BPM, controls and bus. Encoder with push instead of the TEMPO pot. Prototyping on a Pico 2
instead of an Arduino Mega.

## Consequences

- 3 more Extended parts (RP2350B, AOTA inductor, FH34SRJ) and the ES8388: about +8 USD per brick, +9 USD per order.
- The core regulator's layout must copy the Pico 2's.
- The emulated load fits (hall reverb 41-55 % of one core); confirm on a Pico 2 (OI-18).
- BPM detector moved to +3V3 for the 3.3 V ADC.
