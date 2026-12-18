# Product requirements

| Doc | Revision | Status | Date |
| --- | --- | --- | --- |
| PRD | 1.0 | Agreed | 18 Dec 2026 |

What the product is for and the limits it lives within. The testable requirements derived from it are in
[requirements](requirements.md).

## 1. Purpose

A modular, tempo-synced effects chain for the X:FX loop of an Allen & Heath Xone:43 DJ mixer (stereo, unbalanced,
line level). Each effect is a printed **brick** with its own knobs on top; bricks plug into each other side by side,
with a **control brick** at the left and an **end cap** at the right. No cables between bricks.

## 2. User and setting

- A DJ at the mixer. The stack sits beside the Xone:43 (about its depth, up to 438 mm wide with 5 bricks).
- Controls on top like the mixer's; the effect amount is set with the mixer's own X:FX Dry / Wet knobs.
- One builder: boards assembled by JLCPCB, through-hole parts and cases done at home on a hobby 3D printer.

## 3. Use cases

| UC | Use case |
| --- | --- |
| UC-1 | Add effects to the mix that follow the music's tempo, detected automatically or tapped |
| UC-2 | Build a stack and grow it one brick at a time, in any order |
| UC-3 | Use one effect brick on its own (standalone) without the control brick |
| UC-4 | Change the effect of a DSP brick from its panel, without reflashing |
| UC-5 | Update a brick's firmware from the rear, without opening it |
| UC-6 | Use the control brick alone (with the end cap) as a BPM meter / tap tempo with a master effect |

## 4. Product line (v1)

| Board | Role |
| --- | --- |
| Control brick (RP2350B) | mixer send / return, power in, tempo detection and tap, display, bus master, master effect |
| DSP brick (RP2040 + ES8388) | reverb first; any effect in firmware |
| Echo and delay bricks (PT2399) | analog echo / delay, tempo-synced through a DAC |
| End cap | closes the audio loop and the position ladder |

## 5. Constraints

- **Mixer:** Xone:43 X:FX loop, RCA, 0 dBu nominal ([ICD-4](interfaces/ICD-4-mixer.md)).
- **Power:** one 12 V regulated DC supply into the control brick.
- **Manufacturing:** JLCPCB Economic PCBA, SMD on one side only, Basic parts first, every board 100 x 100 mm or less;
  through-hole parts hand-soldered ([manufacturing](manufacturing.md)).
- **Case:** PETG, every part printable on any common printer.
- **Cost:** lowest total cost; about 146 USD for 3 control bricks, 3 DSP bricks and end caps (estimate,
  [manufacturing](manufacturing.md#4-cost-estimate-16-18-dec-2026)).
- **Fail-safe audio:** the music must keep passing if a firmware or codec fails.

## 6. Out of scope for v1

- Hot-plugging bricks.
- More than 5 effect bricks per stack (a 2x15 connector or an MCU per brick would allow it later).
- Two PT2399 bricks of the same type in one stack.
- USB, MIDI (GPIO37 of the control brick is reserved for MIDI / sync in), balanced I/O.
- USB-C or magnetic brick connectors (kept for a v2, [ADR-002](decisions/ADR-002-brick-connector.md)).

## 7. Roadmap (after v1)

- Two more effects are planned: **distortion / bitcrusher** and **phaser / flanger with a synced sweep**. Either can
  be firmware on the DSP brick (a bitcrusher and a flanger fit its dry + wet design; a true phaser only
  approximates) or its own board (OI-16). Own boards would use MCP4725 DACs at 0x60 / 0x61 or 0x64 / 0x65, never
  PWM, and at most 4 pots, 2 DIV buttons and an LED.

| Brick (future) | Knob 1 | Knob 2 | Knob 3 | Knob 4 | DIV buttons |
| --- | --- | --- | --- | --- | --- |
| Distortion / bitcrusher | DRIVE | TONE | CRUSH | LEVEL | to define |
| Phaser / flanger | DEPTH | FEEDBACK | MIX | MODE | sweep division |
