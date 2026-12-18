# ADR-007: Reverb as a reprogrammable DSP brick on an RP2040

| Status | Date |
| --- | --- |
| Accepted | 16 Dec 2026 |

## Context

The reverb brick needed a reverb that sounds good at low cost, and later effects (delay, chorus, flanger,
bitcrusher) would each need a board.

## Options considered

| Option | Verdict |
| --- | --- |
| Belton BTDR-2H reverb module | not taken: 10-12 mm tall, sound; kept as a prototyping spare |
| Two PT2399s, Spin FV-1 | not taken on sound (simulated listening test) and cost |
| **RP2040 + ES8388 codec** | taken: good sound in the listening test, cheap, any effect in firmware |
| RP2350A (C42411118) | not taken for this brick: new MCU block (QFN-60, switching core regulator and its layout rules near audio), one more Extended part; the RP2040 is enough in fixed point |
| USB-C or microSD for updates | drawn and dropped: one firmware holds every effect, nothing to reflash |
| RGB LED (WS2812C-2020, C55160508, Extended) for the effect | not taken: blink code on the single LED |
| OPA1678 instead of NE5532 | not taken: no audible gain here, Extended part |

## Decision

The reverb PCB is a general DSP brick: RP2040, ES8388, 4 knobs, 2 DIV buttons, 1 LED, analog dry path. One firmware
with every effect, effect chosen on the panel. Programming by SWD only, from the rear slot.

## Consequences

- Delay lines limited to about 0.7 s stereo by the 264 KB SRAM.
- DSP bricks get their I2C address by position ([ICD-3](../interfaces/ICD-3-dsp-brick-i2c.md)), so several can share a stack.
- Future effects may be firmware instead of boards (OI-16).

## Records

`kicad/reverb/simulation/reverb_listening_test.html`, `docs/reference/BTDR-2_datasheet.pdf`
