# Virtual DSP brick

The firmware's audio code (`firmware/dsp-brick/dsp`, the same C that runs on the RP2040's core 1) inside a model
of the board (`board_sim.c`): input stage, ES8388 ADC / DAC, DMA buffering, the wet summer and op-amp clipping,
with the values from `kicad/reverb/reverb.kicad_sch` and the codec datasheet (rev 5.0).

| File | What |
| --- | --- |
| `firmware_listening_test.html` | open in a browser. Same layout as the echo page: your track or the built-in loop / hits, the Xone:43 channel (X:FX dry / wet, send level, linear or constant-power law, as modelled in the echo page), the brick's effects, variants and knobs, the control brick's tempo (BPM, TAP, SYNC, DIV- / DIV+, beat click), what reaches the mix and clip LEDs per stage. Self-contained (the model is embedded as WebAssembly) |
| `render_demos.py` | renders `demos/*.wav` (not in git) and prints clipping, peaks per stage |
| `build_sim.py` | rebuilds the DLL and the page after a change to `dsp/` or `board_sim.c` |
| `sim_results.png` | delay echo timing and the headroom sweep of 17 Dec 2026 |
| `listening_test_screenshot.png` | the page, for reference |

## How far to trust it

| | |
| --- | --- |
| Exact | the firmware's arithmetic (integer, so the same on the chip; the page's WebAssembly matches the native build to under one 16-bit step), knob laws, divisions, effect and variant switching |
| Close | levels, gains and clipping points (schematic values, ideal resistors); codec noise and distortion (datasheet typical: ADC 95 dB SNR / -85 dB THD+N, DAC 96 dB / -83 dB) |
| Assumed | the codec's ADC + DAC group delay (24 samples; not in the datasheet): only shifts the wet by a fraction of a millisecond |
| Not modelled | PCB noise, hum and digital whine, supply ripple, part tolerances (codec gain +-5 %), the 80 ms fade when changing effect (the model switches at once), knob ADC noise |

## Results, 17 Dec 2026

- Delay echoes within 0.5 ms of the expected time (1/8 at 124 BPM = 242 ms, plus 1.8 ms latency), ping-pong right
  side at twice the time.
- Typical settings (plate, LEVEL 0.6): clean up to a +10 dBu send peak, where the input stage clips by design.
- LEVEL at maximum with a long DECAY: the wet builds above the dry and the DAC clips from a +4 dBu send; delay
  at maximum FEEDBACK clips at any level. Hard digital clipping: a soft limiter on the wet is needed (to do).
- Idle noise at the output: -87 dBu always (DAC floor x 2.2), -83 dBu with the hall at LEVEL 0.6, -71 dBu at
  LEVEL maximum (the 16-bit delay lines).
