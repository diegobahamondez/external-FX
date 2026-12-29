# external-FX

**Modular, tempo-synced effects for the X:FX loop of the Allen & Heath Xone:43 DJ mixer.**

Each effect is a small brick with its own knobs. Bricks plug into each other side by side with no cables between
them: a control brick on the left, the effect bricks you want, an end cap on the right. The control brick listens to
the music, finds the tempo and keeps every echo, delay and loop on the beat.

> **Status, December 2026: prototype.** The first control brick boards are being made and nothing has run on
> hardware yet. Expect the design to change.

<!-- TODO: replace with a photo of the bricks on the mixer once the first unit is built -->
![The brick standard: effect brick, control brick and end cap (PCB coordinates in mm)](docs/brick-standard.png)

## Features

- **No cables between bricks.** Audio, power and control pass through a header on the left and a socket on the
  right of every brick.
- **Tempo sync.** BPM detection from the mixer's send, or TAP. Each brick's delay follows the beat in beat
  fractions.
- **The dry signal stays analog.** Every brick passes its input straight through and adds its effect on top. A relay
  sends the mixer's send straight back when the unit is off.
- **Control brick:** RP2350B, 2.0" display, encoder, TAP / SYNC / AUTO buttons, a master effect (echo, filter, beat
  repeat or reverb), firmware updates over USB-C.
- **Effect bricks:** PT2399 echo and delay; an RP2040 DSP brick with reverb and stereo / ping-pong delay.
- **One 12 V supply** for the whole stack. Every brick can also be built to work on its own.

## Get one

Assembled, tested bricks will be available at **[TODO: shop or waitlist link]**. Every sale funds the next brick.

News and build logs: **[TODO: link]**

## What is in this repository

| Folder | Contents |
| --- | --- |
| [hardware](hardware/) | Schematic of every board as PDF (no KiCad needed) and as KiCad 10 source, with a bill of materials |
| [firmware](firmware/) | Firmware source: control brick (RP2350B), DSP brick (RP2040), echo v1 (Arduino) |
| [docs](docs/) | How the system works, and the brick standard for anyone who wants to build a compatible brick |

PCB layouts and Gerber files are not published.

## Boards

| Board | Files | State on 29 Dec 2026 |
| --- | --- | --- |
| Control brick (RP2350B, ES8388) | [schematic](hardware/control-brick/control-brick-schematic.pdf), [BOM](hardware/control-brick/control-brick-bom.csv) | Rev 0.8, first boards ordered. Firmware 0.3, host-tested |
| DSP brick (RP2040, ES8388) | [schematic](hardware/dsp-brick/dsp-brick-schematic.pdf), [BOM](hardware/dsp-brick/dsp-brick-bom.csv) | Rev 0.2 schematic. Firmware tested on the PC |
| Echo v1 (PT2399, Arduino UNO shield) | [schematic](hardware/echo-v1/echo-v1-schematic.pdf), [BOM](hardware/echo-v1/echo-v1-bom.csv) | Bench prototype, built |
| Echo v1 adapter | [schematic](hardware/echo-v1-adapter/echo-v1-adapter-schematic.pdf), [BOM](hardware/echo-v1-adapter/echo-v1-adapter-bom.csv) | Rev 0.1 draft: connects the echo v1 to the control brick |
| Echo and delay bricks (PT2399) | - | Being redesigned from the echo v1 |
| End cap | - | To draw |

## License

- **Hardware and documentation:** [CC BY-NC-SA 4.0](LICENSE.md). You may study, build, modify and share them for
  non-commercial purposes, with credit and under the same license.
- **Firmware:** [PolyForm Noncommercial 1.0.0](firmware/LICENSE.md). Free for personal, hobby, educational and
  research use.
- **Selling anything based on this project** needs a commercial license: **[TODO: contact]**.
- Third-party material: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## Credits

- The RP2350B and RP2040 core circuits follow Raspberry Pi's hardware design guides and minimal design.
- The PT2399 delay core follows the application circuit in the Princeton Technology PT2399 datasheet. The idea of
  setting the PT2399's delay with a microcontroller-driven current sink comes from ElectroSmash's
  [Time Manipulator circuit analysis](https://www.electrosmash.com/forum/time-manipulator/400-time-manipulator-circuit-analysis).
- Plate reverb after Jon Dattorro, "Effect Design, Part 1", J. Audio Eng. Soc., 1997.
- Designed with [KiCad](https://www.kicad.org).

## Contributing

Questions, bug reports and ideas are welcome as issues. By sending a pull request you agree that your contribution
is published under this project's licenses and that the author may also use it in commercially licensed products.
