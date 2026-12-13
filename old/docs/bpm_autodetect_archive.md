# BPM Auto-Detect Subsystem (Archived)

> [!NOTE]
> This module has been separated from the main BPM engine plan to simplify the initial implementation. It will be integrated in a later phase.

## Overview

The auto-detect system extracts the BPM from an incoming audio signal using an analog envelope follower and a comparator, providing digital beat pulses to the ATmega328P.

## Hardware: Mode 2 — Auto-Detect (Envelope Follower + LM393)

```
  Audio from       TL072 half-wave      RC envelope       LM393 comparator      ATmega
  signal path      rectifier            follower           (beat pulses)         pin A0 or D-int
  ──────────► ──[diode + op-amp]──► ──[R·C filter]──► ──[+ vs threshold]──► ──────────►
                                    τ ≈ 20–50 ms         sensitivity pot        interrupt or ADC
```

1. A half-wave rectifier (using one half of a TL072 + signal diode) extracts the positive envelope.
2. An RC network (R = 47 kΩ, C = 1 µF → τ ≈ 47 ms) smooths it into a "loudness" curve.
3. The LM393 comparator compares this envelope against a threshold set by the **BPM sensitivity pot** (100 kΩ lin, already in BOM).
4. The LM393 output is **open-collector** → needs a 10 kΩ pull-up to +5 V.
5. The output is a clean digital pulse: HIGH when a beat transient crosses the threshold.
6. The ATmega reads this as a **pin-change interrupt** and measures intervals, same as tap tempo.
7. A low-pass filter in software (moving average of last 8 intervals, rejecting outliers >2× or <0.5× the running average) smooths the BPM reading.

## Archived Pin Assignments

| ATmega Pin | Arduino Pin | Function | Connects to |
|:---:|:---:|:---|:---|
| PC0 (23) | A0 | Envelope follower input (ADC) | LM393 envelope output or direct envelope |
| PB0 (14) | D8 | Auto/Manual toggle switch | SPDT switch |

## Firmware Integration Notes

### `bpm_detect.h / .cpp` (Archived parts)
- Auto-detect: ISR-driven interval measurement, 8-beat moving average with outlier rejection
- Mode switch (auto/manual toggle) logic.

### `bpm_engine.ino` (Archived parts)
- ISR for auto-detect beat pulse handling.

## Implementation Order (Original Phase 9)
| Phase | What | Dependencies |
|:---:|:---|:---|
| **9** | Wire envelope follower + LM393 for auto-detect. Test with music. | TL072, LM393, diode |

## Verification (Original Phase 10)
- Test auto/manual toggle functionality.
- Verify beat pulse stability with complex rhythmic material.
