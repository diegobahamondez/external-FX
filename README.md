# external-FX

Modular effects chain for the X:FX loop of an Allen & Heath Xone:43 mixer (stereo, unbalanced, line level).

- Each effect is a printed **brick** with its own knobs on top. Bricks plug into each other side by side, with a
  control brick (Arduino Nano, display, tap, tempo, the mixer's send / return jacks) at the left and an end cap at
  the right. No cables between bricks. The Nano does tempo sync only: no audio passes through it.
- Each effect passes its input unchanged and adds its effect on top.
- One 12 V regulated supply, into the control brick.

## Rules every board follows

All of these are in `docs\stack-interface.md`; the reasons for the connector choice are in `docs\connector-research.md`.

- **Brick or standalone, same PCB.** Every board works on its own or as a brick; only the hand-soldered parts
  differ (standalone: 3.5 mm FX IN / OUT jacks and a DC jack; brick: the two side connectors). BPM features are
  optional (section 1b).
- **Brick connector:** 2x13 2.54 mm, pin header on the LEFT edge, socket on the RIGHT edge, printed alignment
  pegs longer than the pins. Line audio through it is fine. **No hot-plugging.**
- **Up to 5 effect bricks** per stack (five SEL lines). Only one brick of each type (I2C address per type).
- **JLCPCB** makes the PCBs and places the SMD parts (Basic / Preferred first); everything through-hole is
  hand-soldered. Boards 100 x 100 mm or less (section 9).
- Brick geometry (sizes, heights, knob and connector positions): section 1a and `docs\brick-standard.png`,
  drawn by `docs\tools\draw_brick_standard.py`.

## Boards

| Board | Folder | State on 16 Dec 2026 |
| --- | --- | --- |
| Echo v1 (PT2399, UNO shield) | `kicad\echo` | Ordered 11 Dec. Old UNO stack: bench use, not a brick |
| Echo / delay bricks (PT2399) | - | To redesign from the echo v1 (`docs\stack-interface.md` 7) |
| Reverb brick (RP2040 + ES8388) | `kicad\reverb` | Schematic drawn with the standalone option, ERC clean (`docs\stack-interface.md` 6). Listening test in `kicad\reverb\simulation`. Layout next |
| Control brick (Nano) | `kicad\control` | Schematic drawn, ERC clean (`docs\stack-interface.md` 5). Layout next |

How the bricks connect is written in `docs\stack-interface.md`. Change that file first, then the boards.
Why bricks: `docs\enclosure-plan.md`.

## Folders

| Folder | What is in it |
| --- | --- |
| `docs` | The stack interface. `docs\reference` holds datasheets and saved pages and is not in git |
| `kicad\lib` | Symbols and footprints shared by all boards |
| `kicad\echo`, `kicad\delay`, `kicad\reverb`, `kicad\control` | One folder per board |
| `firmware` | Arduino code, to be written from scratch to `docs\stack-interface.md`. The May sketch is in `old\firmware` |
| `old` | Superseded designs and documents, see `old\README.md` |

## Shared library

Each project reaches the library through its own library tables with a path relative to the project
(`${KIPRJMOD}/../lib/...`), so the repository works from any folder.

- `kicad\lib\fx-parts.kicad_sym`: symbols. Nickname `fx-parts`.
- `kicad\lib\fx-parts.pretty`: footprints. Nickname `fx-parts`. The echo project calls the same folder
  `echo-parts`, the name its schematic and board were drawn with.
