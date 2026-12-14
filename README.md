# external-FX

Modular effects chain for the X:FX loop of an Allen & Heath Xone:43 mixer (stereo, unbalanced, line level).

- The boards stack as Arduino UNO shields. The UNO does tempo sync only: no audio passes through it.
- Each effect board passes its input unchanged and adds its effect on top. Boards are chained with
  3.5 mm stereo patch cables.
- One 12 V regulated supply feeds the whole stack through the UNO's VIN pin.
- The control board sits on top and carries everything the hand touches, plus the reverb module.

## Boards

| Board | Folder | State on 13 Dec 2026 |
| --- | --- | --- |
| Echo (PT2399) | `kicad\echo` | Laid out, production files made on 11 Dec |
| Delay (PT2399) | `kicad\delay` | Early draft, to be redone from the echo board |
| Control + reverb (BTDR-2H) | `kicad\control` | Panel, pins and parts decided (`docs\stack-interface.md` 7), schematic not started |

How the boards connect is written in `docs\stack-interface.md`. Change that file first, then the boards.

## Folders

| Folder | What is in it |
| --- | --- |
| `docs` | The stack interface. `docs\reference` holds datasheets and saved pages and is not in git |
| `kicad\lib` | Symbols and footprints shared by all boards |
| `kicad\echo`, `kicad\delay`, `kicad\control` | One KiCad project per board |
| `firmware` | Arduino code, to be written from scratch to `docs\stack-interface.md`. The May sketch is in `old\firmware` |
| `old` | Superseded designs and documents, see `old\README.md` |

## Shared library

Each project reaches the library through its own library tables with a path relative to the project
(`${KIPRJMOD}/../lib/...`), so the repository works from any folder.

- `kicad\lib\fx-parts.kicad_sym`: symbols. Nickname `fx-parts`.
- `kicad\lib\fx-parts.pretty`: footprints. Nickname `fx-parts`. The echo project calls the same folder
  `echo-parts`, the name its schematic and board were drawn with.
