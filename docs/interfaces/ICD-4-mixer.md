# ICD-4: Mixer interface (Allen & Heath Xone:43 X:FX loop)

| Doc | Revision | Status | Date |
| --- | --- | --- | --- |
| ICD-4 | 1.0 | Agreed; mixer behaviour to confirm by test (OI-26) | 18 Dec 2026 |

What the stack connects to. Source: Allen & Heath, *Xone:43 User Guide*, AP9968 issue 2 (2018),
allen-heath.com. Only the control brick connects to the mixer.

## 1. Connection

| Mixer (rear) | Cable | Control brick |
| --- | --- | --- |
| X:FX SEND L / R (RCA) | 2 x RCA | FX IN L (J3, white) / FX IN R (J5, red) |
| X:FX RETURN L / R (RCA) | 2 x RCA | FX OUT L (J4, white) / FX OUT R (J6, red) |

Stereo, unbalanced, line level.

## 2. Levels (mixer data)

| Item | Value |
| --- | --- |
| X:FX send, nominal / maximum | 0 dBu / +20 dBu |
| Recommended operation | channel and main meters averaging 0, peaks at or below +6 |
| X:FX residual / mix noise | -77 dBu |
| Return input impedance | **not published**: assumed 10 k or more (measure, OI-26) |

What the stack offers ([ICD-1](ICD-1-brick-connector.md), [control brick](../design/control-brick.md)): FX IN
loaded by 18 k (first brick or end-cap return path) plus the BPM tap (100 k per channel); FX OUT 470 ohm. Analog
stages clip at about +10.8 dBu, the codecs reach full scale at about +10 dBu: about 5 dB above the mixer's
recommended +6 peaks. **The mixer can overdrive the stack** (its send goes to +20 dBu): keep the meters out of
the +10 LED.

## 3. How the mixer uses the loop

- Each channel has an **X:FX Dry / Wet** control. Guide: at Dry none of the signal goes to the loop; at the
  centre "half of the signal is sent to external effects, while the other half is unaffected"; at Wet all of it is
  sent (and that channel's VCF filter is bypassed).
- The **return goes to the main mix bus**, or through the VCF filter when the filter section's X:FX button is on.
- So the mixer **splits** a channel between its own dry path and the loop, and adds the return back.

## 4. Requirement this places on the stack

The stack returns **dry + wet** (analog dry path, [ADR-005](../decisions/ADR-005-analog-dry-path.md)). With the knob
at position k (0 = Dry, 1 = Wet) and a linear split, the mix gets

$$(1-k)\,x + \big(g\,kx + \text{wet}(kx)\big) = x + \text{wet}(kx) \quad \text{when } g = 1$$

so the music keeps its level at any knob position and the knob sets the amount of effect. This holds only if the
loop gain g from FX IN to FX OUT is 1, not inverted, with no delay on the dry: the reason for requirement AUD-005
([requirements](../requirements.md)). A digitally delayed dry would comb-filter against the mixer's own dry; a
wet-only return would make the music quieter as the knob turns up.

Consequences:

- Turning a channel back to Dry stops the send, but reverb and echo tails ring out on the return.
- Tempo detection hears only what is sent: nothing at Dry, half the level at the centre (the control brick then
  holds the last tempo).
- Not confirmed from the guide: the split law (linear or constant power; constant power would lift the dry about
  3 dB at the centre) and whether the return follows the channel fader / crossfader. Both by the tone test of the
  [test plan](../verification/test-plan.md#5-stack-and-mixer).
