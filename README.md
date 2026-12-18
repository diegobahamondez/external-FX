# external-FX

Modular effects chain for the X:FX loop of an Allen & Heath Xone:43 mixer (stereo, unbalanced, line level).

- Each effect is a printed **brick** with its own knobs on top. Bricks plug into each other side by side, with a
  control brick (RP2350B, display, tap, encoder, master effect, the mixer's send / return jacks) at the left and an end cap at
  the right. No cables between bricks. The control brick does the tempo sync and one master effect at the end of the chain.
- Each effect passes its input unchanged and adds its effect on top.
- One 12 V regulated supply, into the control brick.

## Rules every board follows

All of these are in `docs\stack-interface.md`; the reasons for the connector choice are in `docs\connector-research.md`.

- **Brick or standalone, same PCB.** Every board works on its own or as a brick; only the hand-soldered parts
  differ (standalone: 3.5 mm FX IN / OUT jacks and a DC jack; brick: the two side connectors). BPM features are
  optional (section 1b).
- **Brick connector:** 2x13 2.54 mm, pin header on the LEFT edge, socket on the RIGHT edge, printed alignment
  pegs longer than the pins. Line audio through it is fine. **No hot-plugging.**
- **Up to 5 effect bricks** per stack (five SEL lines). Only one brick of each type (I2C address per type), except DSP bricks, which get their address by position.
- **JLCPCB** makes the PCBs and places the SMD parts (Basic / Preferred first); everything through-hole is
  hand-soldered. Boards 100 x 100 mm or less (section 9).
- Brick geometry (sizes, heights, knob and connector positions): section 1a and `docs\brick-standard.png`,
  drawn by `docs\tools\draw_brick_standard.py`.

## Boards

| Board | Folder | State on 16 Dec 2026 |
| --- | --- | --- |
| Echo v1 (PT2399, UNO shield) | `kicad\echo` | Ordered 11 Dec. Old UNO stack: bench use, not a brick |
| Echo / delay bricks (PT2399) | - | To redesign from the echo v1 (`docs\stack-interface.md` 7) |
| Reverb / DSP brick (RP2040 + ES8388) | `kicad\reverb` | Schematic drawn with the standalone option, one firmware for all effects (SWD), knob 4, ERC clean; design review fix (codec divider to GNDA) applied 16 Dec (`docs\stack-interface.md` 6, 6a). Listening test in `kicad\reverb\simulation`. Firmware started (`firmware\dsp-brick`, PC-tested). Layout next |
| Control brick (RP2350B) | `kicad\control` | Redesigned 17 Dec: RP2350B, 2.0 in IPS display, encoder, ES8388 master effect between RET and FX OUT, four RCA jacks. Schematic ERC clean (`docs\stack-interface.md` 1a, 5). Master effect emulated 17 Dec: hall reverb 41-55 % of one core, fits (confirm on a Pico 2). Display ZIF moved left of the panel. Layout next |

How the bricks connect is written in `docs\stack-interface.md`. Change that file first, then the boards.
Why bricks: `docs\enclosure-plan.md`.

## Folders

| Folder | What is in it |
| --- | --- |
| `docs` | The stack interface. `docs\reference` holds datasheets and saved pages and is not in git |
| `kicad\lib` | Symbols and footprints shared by all boards |
| `kicad\echo`, `kicad\delay`, `kicad\reverb`, `kicad\control` | One folder per board |
| `firmware` | `firmware\dsp-brick`: RP2040 firmware of the reverb / DSP brick (Pico SDK, started 16 Dec 2026). RP2350B code for the control brick still to write. The May sketch is in `old\firmware` |
| `old` | Superseded designs and documents, see `old\README.md` |

## Shared library

Each project reaches the library through its own library tables with a path relative to the project
(`${KIPRJMOD}/../lib/...`), so the repository works from any folder.

- `kicad\lib\fx-parts.kicad_sym`: symbols. Nickname `fx-parts`.
- `kicad\lib\fx-parts.pretty`: footprints. Nickname `fx-parts`. The echo project calls the same folder
  `echo-parts`, the name its schematic and board were drawn with.
