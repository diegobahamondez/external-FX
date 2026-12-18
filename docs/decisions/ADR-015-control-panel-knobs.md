# ADR-015: Control brick panel with three knobs; its SMD parts on the bottom side

| Status | Date |
| --- | --- |
| Accepted | 18 Dec 2026 |

## Context

The master effect (CTL-009) has four sound controls per effect: level, feedback or decay, tone, and a time that
follows the tempo. With only the encoder, every one but the level sat in a menu: unusable while mixing. The panel had
no room for knobs: the display sat in the middle, and the SMD switches, LEDs and the rest of the top side took the
remaining space.

## Options considered

| Option | Verdict |
| --- | --- |
| Encoder only, one "amount" macro and the menu for the rest | no new parts, but the sound is changed through menus |
| Two knobs in the column right of the display | fits without moving anything; still one parameter per effect in a menu |
| **Three knobs; display 12 mm to the left; every SMD part on the bottom side** | every live parameter on its own control, as on the effect bricks (LEVEL, FEEDBACK / DECAY, TONE, and the time from the BEAT encoder) |

JLCPCB Economic PCBA assembles one side, either side, at the same price (JLCPCB assembly capabilities; confirm in the
order form).

## Decision

- **Top side: the panel only**, all through hole and hand-soldered: display module, three pots (the DSP brick's CTR
  R0902 50 k linear), the encoder, TAP / SYNC / AUTO as 6 x 6 x 13 mm switches (K2-1102DP-S3SW-04, C136674), four
  3 mm LEDs on spacers, the brick socket, the SWD header.
- **Bottom side: every SMD part**, assembled by JLCPCB (Economic, one side), beside the RCA and DC jacks that already
  hang there.
- **Panel** ([ICD-2 section 5](../interfaces/ICD-2-brick-mechanics.md#5-control-brick-pcb-95-x-95)): knobs LEVEL,
  FEEDBACK / DECAY, TONE in a front row; TAP front right; SYNC and AUTO with their LEDs behind the knobs; display
  rear left; encoder (BEAT, menu) right of the display.
- **Knobs to the RP2350B's free ADC inputs** GPIO43-45 (ADC3-5), each pot from +3V3 (the ADC reference) to GND with
  100 nF on the wiper.

## Consequences

- Live: three knobs, the encoder for the beat division and a click for on / off; the menu only for choosing the
  effect and its variant. Tempo nudge moves to TAP held + encoder.
- 10 more hand-soldered parts (3 pots, 3 switches, 4 LEDs); the SMD switches and LEDs leave the assembly BOM.
- MFG-001 becomes "SMD on one side"; MECH-003 allows the control brick's SMD parts below its PCB.
- The layout had only the connectors and panel parts placed: moving everything costs no routing.
- Under the display there is no longer a height limit (nothing on the top side there).
