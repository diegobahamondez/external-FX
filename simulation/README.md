# PT2399 echo — listening-test simulation

A browser page that plays a track through a model of the echo board in the Xone:43 X:FX loop.

- **New PCB**: re-fitted on 13 Dec 2026 to `echo.kicad_sch` as saved that day at 14:28.
- **Original PCB** and **Breadboard**: unchanged, fitted on 8 Dec 2026 to the original echo board.

## Run it

Open `echo_listening_test.html` in a browser and choose an audio file. The page is self-contained:
the audio engine and the fitted model are embedded, nothing is loaded from disk or the network.

## What the 13 Dec re-fit changed on the new board

| | 8 Dec (echo_v2) | 13 Dec schematic |
| --- | --- | --- |
| Dry path | mono, from the U3B buffer | stereo, each input straight to its own output amp (R29 / R27) |
| Dry level, own channel | 0 to +0.35 dB over ECHO LVL | 0 to +0.3 dB |
| Dry crossfeed to the other channel | — | −47 dB at ECHO LVL 0, −28 dB at mid travel, −35 dB at full |
| Echo return at ECHO LVL 50 % / 100 % | −5.9 / +0.8 dB | −7.3 / 0.0 dB |
| Output gain | R15 18 k + trimmer RV3 | R15, R33 21.5 k, fixed |
| Supply seen by U3, U6 | 8.6 V, bias 4.3 V | 11.6 V, bias 5.8 V (clip points moved with it) |
| Tempo sync sink | assumed: 1 kΩ, 0–5 mA, clock ÷256 | R41 2 kΩ after R37 / R38, 0–0.78 mA, shortest 67 ms, clock ÷16 |

Input filter, PT2399 filters and the feedback path came out within 1 % of the 8 Dec values.

## How well it matches SPICE (new board, 20 Hz – 20 kHz)

- Fitted blocks: input → delay 0.11 dB, dry 0.07 dB, echo return 0.10 dB, delay → wet node 0.5 dB up to FEEDBACK 70 %.
  At FEEDBACK 100 % the echo's top end reads low (−1.8 dB at 5 kHz, −2.5 dB at 19 kHz), and the feedback path is
  up to 1.5 dB low around 11 kHz. Both are limits of the filter forms, the same as on 8 Dec.
- `engine.js` impulse response against ngspice with an ideal delay, X:FX fully wet, four settings: within 0.6 dB,
  0.84 dB at FEEDBACK 100 %. See `engine/engine_vs_spice_2026-12-13.png`.

Assumed, as on 8 Dec: Xone send 100 Ω and return 10 kΩ per channel, 0.4 V lost in D1, PT2399 converter gain 1.
The PT2399 itself is a linear model: no aliasing, clock noise or companding.

## spice/

| File | What it is |
| --- | --- |
| `refit_model.py` | The whole re-fit: netlist export, deck, ngspice sweeps, fits, checks. Runs in Vector's kicad_script (it uses KiCad's ngspice). Writes the dated files below and `engine/model.json`. |
| `echo_2026-12-13.cir` | ngspice deck of the audio path of the 13 Dec schematic, with the `OA` and `PT2399` models inside. Pots at mid travel, left input driven. `Vg` DC 1 closes the delay path, `Vinj` AC 1 drives the echo path alone. |
| `echo_2026-12-13_netlist.xml` | KiCad netlist the deck was generated from. |
| `ac_extract_2026-12-13.json` | ngspice AC results per block, 5 Hz – 24 kHz, 11 positions of each pot, plus five closed-loop references. |
| `refit_report_2026-12-13.json` | Operating point, parts left out of the deck, and the fit errors. |
| `model_vs_spice_2026-12-13.png` | Fitted blocks against ngspice. |
| `echo_v2.cir`, `echo_v2_netlist.xml`, `transient_echo_v2.npz` | 8 Dec record of echo_v2. No longer used by the page. |
| `echo_original_netlist.xml`, `ac_extract.json`, `ac_transfer.json`, `model_vs_spice.png` | 8 Dec data. Still the source of the original board's model (`old` in `ac_extract.json`). |

The decks have no analysis line. In ngspice: `source echo_2026-12-13.cir`, then for example `ac dec 20 10 20k`.

## engine/

| File | What it is |
| --- | --- |
| `engine.js` | The audio engine, identical to the two copies embedded in the page. |
| `model.json` | The fitted filters, gains and pot laws, identical to `MODEL` in the page. |
| `embed_in_page.py` | Copies `engine.js` and `model.json` into the page after either changes. |
| `test_engine.js` | `node test_engine.js`: impulse responses, 1 kHz burst and X:FX sweep. Rewrites `test_results.json` and writes three `ir_*.f32` files next to it. |
| `test_tempo_sync.js` | `node test_tempo_sync.js ../echo_listening_test.html`: checks the delay time against the beat click. |
| `test_results.json` | Results of `test_engine.js` with the 13 Dec model. |
| `engine_vs_spice_2026-12-13.png` | Engine output against ngspice, new board. |
| `engine_vs_model.png` | 8 Dec plot, engine against the 8 Dec model. |

## Re-fitting after the schematic changes

1. Save the schematic, then have Vector run `spice/refit_model.py`. Check the errors it prints.
2. Run `engine/embed_in_page.py`, then the two Node tests.

The script covers values and the audio topology it already knows (inputs, U3, U1, U6, the four pots). A change to
the signal routing, the supply or the tempo-sync hardware also needs `engine.js` or the page's `SYNC_HW` edited by hand.
