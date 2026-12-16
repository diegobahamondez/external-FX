# Reverb board — listening test

A browser page to hear the reverb board before it is built: RP2040 + ES8388 codec, decided on 16 Dec 2026
(`docs\stack-interface.md` 6). The engine runs the two algorithms the firmware will run.

## Run it

Open `reverb_listening_test.html` in a browser. Load a track, or use the built-in 124 BPM loop or the single hits
(best for hearing tails). Keys 1 / 2 switch algorithm while it plays, B bypasses, space plays / pauses.
The page is self-contained: nothing is loaded from disk or the network.

What the page models, as on the board:

- Stereo dry at unity (analog on the board), L + R mono feed into the codec, wet L / R added to the dry.
- REV LVL (audio-taper law), REV TONE (wet low-pass 1.5-16 kHz), REV DECAY and the pre-delay are firmware settings.
  The pre-delay can follow a tempo and note division, as it will when the Arduino sends the BPM over I2C.
- Codec noise floor -95 dBFS, assumed from the ES8388's ADC SNR. Digital full scale of the track = codec full scale.
- Both algorithms are calibrated to the loudness of the feed (pink noise) and start at T60 2.5 s at 1 kHz.

Not modelled: the codec's anti-alias filters and converter distortion, fixed-point rounding in the firmware
(the delay lines will be 16-bit), the analog stages around the codec.

| # | Algorithm | What it is |
| --- | --- | --- |
| 1 | Plate | Dattorro's plate (J. Audio Eng. Soc. 1997), modulated tank, pre-delay |
| 2 | Hall | 8-line modulated feedback delay network, early reflections, pre-delay, T60 0.8-8 s |

## engine/

| File | What it is |
| --- | --- |
| `engine.js` | The audio engine: both algorithms and the board section. Embedded in the page. The firmware ports it. |
| `test_engine.js` | `node test_engine.js`: calibration, impulse responses, T60 per band, echo density, stability at maximum decay, pre-delay, delay memory. Writes `calibration.json`, `test_results.json`, `ir_*.f32` (not in git). |
| `page_template.html` | The page without its data. |
| `build_page.py` | Embeds engine, calibration, results and IR envelopes into `../reverb_listening_test.html`; draws `../reverb_impulse_responses.png`. |

After changing `engine.js`: `node test_engine.js`, then `python build_page.py`.

## Results on 16 Dec 2026 (default settings, 48 kHz)

| | Plate | Hall |
| --- | --- | --- |
| T60 250 Hz / 1 kHz / 4 kHz (s) | 2.62 / 2.55 / 2.23 | 2.77 / 2.63 / 2.02 |
| Echo density 50 / 100 / 300 ms (1 = smooth) | 0.74 / 0.68 / 0.87 | 0.67 / 0.92 / 0.98 |
| L/R correlation of the tail | -0.01 | -0.04 |
| 125 ms pre-delay measured as | 125 ms | 125 ms |
| Delay memory, 16-bit, incl. 0.6 s pre-delay | 164 kB | 134 kB |
| Stable at maximum decay | yes | yes |

The memory figures round every delay line up to a power of two; the RP2040 has 264 kB of RAM. One algorithm is
loaded at a time.

Earlier candidates (BTDR-2H, PT2399 x 2, Spin FV-1) were compared by ear on 16 Dec 2026 and dropped with their models.
