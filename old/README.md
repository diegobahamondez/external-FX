# old

Superseded files, moved here on 13 Dec 2026. Nothing in them was changed or deleted: to undo a move, put
the item back at its original path.

| Now in `old\` | Original path under `external-FX\` | Why it is here |
| --- | --- | --- |
| `kicad\fx_unit_from_scratch\` | `kicad\fx_unit_from_scratch\` | Single-board design with the echo, delay and reverb drafts. Replaced by the stacked boards. |
| `kicad\PT2399 Echo\` | `kicad\modular\PT2399 Echo\` | Echo board before it became a UNO shield (last saved 16 Nov). Replaced by `kicad\echo`. |
| `kicad\echo_v2\` | `kicad\modular\PT2399 Echo Shield\echo_v2\` | 8 Dec state of the echo shield: 78 parts, no tempo sync. `kicad\echo` (117 parts) continues from it. |
| `kicad\btdr-2h.bak` | `kicad\btdr-2h.bak` | Backup of the reverb symbol library. The library is now `kicad\lib\fx-parts.kicad_sym`. |
| `docs\CONTEXT.md` | `CONTEXT.md` | Describes the May concept: +-12 V supply, ATmega328P on breadboard, through-hole parts. |
| `docs\bpm_engine_plan.md` | `bpm_engine_plan.md` | Tempo plan with PWM / digital pots. The echo shield uses an I2C DAC instead. |
| `docs\bpm_autodetect_archive.md` | `bpm_autodetect_archive.md` | Archived by its own title. |
| `docs\phase3_reverb_stage_wiring.md` | `phase3_reverb_stage_wiring.md` | Breadboard wiring of the BTDR-2H on +-12 V. Still useful as notes on the module. |
| `docs\master_bom.csv` | `master_bom.csv` | Parts ordered in May for the through-hole build. Still the record of parts in stock. |
| `firmware\bpm_engine\` | `firmware\bpm_engine\` | Moved on 14 Dec 2026. May sketch: PWM delay control on D3, TM1637 on D2 / D8. Its pin map does not match the stack; the firmware is to be written from scratch. |
| `ordered_components.csv` | (new, 14 Dec 2026) | Parts ordered, with store, order number and prices. |
| `docs\stack-interface_2026-12-18.md` | `docs\stack-interface.md` | Moved 18 Dec 2026: the single contract as it was before the documentation was split (see `docs\stack-interface.md` for the section map). Unchanged copy. |
| `docs\echo-v1-uno-stack.md` | appendix of `docs\stack-interface.md` | Moved 18 Dec 2026: interface of the echo v1 UNO stack (boards ordered 11 Dec 2026). |
| `docs\control-panel-plan.png` | `docs\control-panel-plan.png` | Moved 18 Dec 2026: UNO-era control board plan (TM1637, BTDR-2H). |
| `breadboard\` | (new, 14 Dec 2026) | Mega 2560 breadboard of the echo controls and tap tempo with parts on hand: KiCad schematic and firmware. See `breadboard\README.md`. |

The KiCad folders here are not in git (about 200 MB with their backups); the documents are.

Also on 13 Dec 2026 the current projects moved: `kicad\modular\PT2399 Echo Shield\echo` to `kicad\echo` and
`kicad\modular\PT2399 Delay shield\delay` to `kicad\delay`. Netlists and reports recorded before that date
(`kicad\echo\simulation\spice\*_netlist.xml`, `refit_report_2026-12-13.json`) still name the old paths as
their source. They are records: nothing reads those paths.
