# external-FX

Modular effects chain for the X:FX loop of an Allen & Heath Xone:43 mixer (stereo, unbalanced, line level).

- Each effect is a printed **brick** with its own knobs on top. Bricks plug into each other side by side, with a
  **control brick** (RP2350B, display, tap, encoder, master effect, the mixer's send / return jacks) at the left and
  an **end cap** at the right. No cables between bricks.
- The control brick detects the tempo, syncs the bricks to it and runs one master effect at the end of the chain.
- Each effect passes its input unchanged and adds its effect on top. One 12 V regulated supply, into the control
  brick. No hot-plugging.

**Documentation:** start at [docs/README.md](docs/README.md). The contract between boards is in
[docs/interfaces](docs/interfaces/); change it first, then the boards.

## Boards

| Board | Folder | Design | State on 18 Dec 2026 |
| --- | --- | --- | --- |
| Control brick (RP2350B) | `kicad/control` | [design](docs/design/control-brick.md), [firmware](docs/design/control-firmware.md) | Schematic rev 0.6, ERC clean; three knobs, all SMD on the bottom (ADR-015). Board: panel and connectors placed, SMD placement and routing next. Firmware 0.1 (`firmware/control-brick`): builds, host-tested, not on hardware yet |
| Reverb / DSP brick (RP2040 + ES8388) | `kicad/reverb` | [design](docs/design/dsp-brick.md) | Schematic rev 0.2 with the standalone option, ERC clean, design-review fixes applied. Firmware started (`firmware/dsp-brick`, PC-tested). Layout next |
| End cap | - | [design](docs/design/end-cap.md) | Decided: its own bare through-hole PCB (13 x 46). To draw |
| Echo / delay bricks (PT2399) | - | [design](docs/design/pt2399-bricks.md) | To redesign from the echo v1 |
| Echo v1 (PT2399, UNO shield) | `kicad/echo` | `old/docs/echo-v1-uno-stack.md` | Ordered 11 Dec 2026. Bench use, not a brick |

What is still open before the order: [docs/open-items.md](docs/open-items.md).

## Folders

| Folder | What is in it |
| --- | --- |
| `docs` | Requirements, interfaces, board designs, decisions, verification, manufacturing. `docs/reference` holds datasheets and saved pages and is not in git |
| `kicad/lib` | Symbols and footprints shared by all boards |
| `kicad/echo`, `kicad/delay`, `kicad/reverb`, `kicad/control` | One folder per board |
| `firmware` | `firmware/control-brick`: RP2350B firmware of the control brick. `firmware/dsp-brick`: RP2040 firmware of the DSP brick (its `dsp/` code is shared). `firmware/bench-pico2`: master-effect benchmark for the RP2350. All Pico SDK |
| `old` | Superseded designs and documents, see `old/README.md` |

## Shared library

Each project reaches the library through its own library tables with a path relative to the project
(`${KIPRJMOD}/../lib/...`), so the repository works from any folder.

- `kicad/lib/fx-parts.kicad_sym`: symbols. Nickname `fx-parts`.
- `kicad/lib/fx-parts.pretty`: footprints. Nickname `fx-parts`. The echo project calls the same folder
  `echo-parts`, the name its schematic and board were drawn with.
