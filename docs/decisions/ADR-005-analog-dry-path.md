# ADR-005: Analog dry path: out = in - wet

| Status | Date |
| --- | --- |
| Accepted | 16 Dec 2026 |

## Context

Every effect brick passes its input and adds its effect on top. A DSP effect goes through an ADC and a DAC with some
latency, and firmware or codecs can fail. The Xone:43 X:FX loop splits each channel between the mixer's dry and the
loop, and adds the return back ([ICD-4](../interfaces/ICD-4-mixer.md)).

## Options considered

- Digital dry (codec in to codec out): latency comb-filters against the mixer's own dry; silence if the firmware fails.
- Wet-only return: the music gets quieter as the mixer's Dry/Wet turns up.
- **Analog dry with the wet summed in.**

## Decision

Two NE5532 stages per channel: an inverting buffer, then an inverting summer of the dry and the wet:
out = -(-in + wet) = in - wet. The dry passes at unity, not inverted, with no delay. The firmware can invert the wet
to make it in + wet.

## Consequences

- The dry passes if the firmware or the codec fails.
- With the Xone:43 the music keeps its level at any Dry/Wet setting, provided the loop gain is 1
  (AUD-005, [analyses](../verification/analyses.md#4-loop-gain-through-a-full-stack)).
- Effects that must replace the dry (true phaser, tremolo, wah) only approximate.
- Used on the DSP brick and on the control brick's master effect.
