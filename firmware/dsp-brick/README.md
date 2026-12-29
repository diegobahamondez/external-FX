# DSP brick firmware (RP2040 + ES8388)

Firmware for the reverb / DSP brick, `kicad/reverb` (schematic rev 0.2), to `docs/design/dsp-brick.md`.
C, Raspberry Pi Pico SDK 2.1.1 or later. One firmware holds every effect.

State on 18 Dec 2026: tested on the PC only (no board yet). The audio code is checked against the listening-test
engine; the firmware builds with the Arm toolchain (`.tools`, with `-Dpioasm_DIR` from the control brick's
`build.ps1`) but has not run.

## What it does

| | |
| --- | --- |
| Effects | 1 reverb (plate = Dattorro, hall = 8-line FDN; ported from `kicad/reverb/simulation/engine/engine.js`), 2 delay (stereo / ping-pong, tempo-synced) |
| Knobs | 1 LEVEL (every effect). Reverb: 2 TONE, 3 DECAY, 4 PRE-DELAY (0-250 ms). Delay: 2 TONE, 3 FEEDBACK, 4 TIME (20-900 ms) |
| DIV- / DIV+ | note division of the pre-delay / delay time when the control brick sends a tempo (FREE = knob 4) |
| Both, short | variant: plate / hall, stereo / ping-pong |
| Both, hold 2 s | effect select: DIV- / DIV+ step, a 2 s pause confirms. Wet fades out and in, choice saved in flash |
| LED | N blinks = effect N at power-up, while selecting and after a change; then on (gaps at the tempo when synced); fast blink = codec or audio clock missing |
| Stack bus | I2C slave, address assignment through SEL1: `docs/interfaces/ICD-3-dsp-brick-i2c.md` (proposed) |
| Standalone | everything above works with no control brick |

## How it is built

- **Core 1** does audio only: PIO0 runs an I2S slave (the codec is clock master, 48 kHz, 16-bit), four DMA
  channels ping-pong 32-frame blocks, the DMA interrupt runs the effect. Added latency about 1.3 ms.
  Everything on that path is in RAM, so core 0 can save settings to flash without interrupting the audio.
- **Core 0**: knobs, buttons, LED, I2C slave, settings, and the float maths that turns knob positions into
  fixed-point coefficients (handed to core 1 through a seqlock).
- **Fixed point** (the M0+ has no FPU): Q14 samples (6 dB headroom), Q15 coefficients, 16-bit delay lines.
  Every shift in a feedback path rounds; a plain `>>` left a DC residue in the tanks (found by the tests).
- **Clock 200 MHz** (officially supported since SDK 2.1.1; the SDK raises the core to 1.15 V). The hall needs
  about 2200 cycles a sample by a count of its M0+ code: 53 % of the 200 MHz budget, 80 % at 133 MHz.
- **Codec**: ES8388 in USB mode (MCLK = the RP2040's 12 MHz crystal on GPOUT0, fs = MCLK / 250), BCLK set to
  MCLK / 5 = 2.4 MHz so the PIO has margin (the automatic setting would be BCLK = MCLK = 12 MHz).
- **Memory**: 176 kB delay arena shared by the effects (plate 130 kB, hall 105 kB, delay 173 kB).

| File | What |
| --- | --- |
| `src/board.h` | pins, from the schematic's netlist |
| `src/main.c` | start-up, panel gestures, main loop |
| `src/audio_io.c`, `src/i2s_duplex.pio` | I2S through PIO and DMA, core 1 interrupt |
| `src/es8388.c` | codec set-up (datasheet rev 5.0 register by register) |
| `src/controls.c`, `src/led.c` | pots, buttons, LED patterns |
| `src/stack_i2c.c` | I2C slave and address assignment |
| `src/settings.c` | settings in the last flash sector |
| `dsp/` | portable audio code (no SDK): building blocks, engine, effects; `fx_table.c` lists this brick's effects, `fx_common.c` holds the note divisions (ICD-3) shared with the control brick, which reuses `dsp/` for its master effect |
| `test/` | host tests: `host_fx.c`, `decay_js.js`, `analyse.py` |
| `boards/fx_dsp_brick.h` | SDK board file: 16 MB W25Q128, 200 MHz |

## Build and flash

Needs CMake, Ninja (or make), the Arm GNU toolchain (`arm-none-eabi-gcc`) and the Pico SDK 2.1.1+. The
"Raspberry Pi Pico" extension for VS Code installs all of them.

```
cd firmware/dsp-brick
mkdir build && cd build
cmake .. -G Ninja -DPICO_SDK_FETCH_FROM_GIT=on
ninja
```

Flash through J3 with a Raspberry Pi Pico running the debugprobe firmware (GND, SWCLK, SWDIO):

```
openocd -f interface/cmsis-dap.cfg -f target/rp2040.cfg -c "adapter speed 5000" -c "program dsp_brick.elf verify reset exit"
```

UART log on J3 pin 4 (GP0, 115200 baud, connect to the probe's UART RX): codec status, effect, audio blocks,
overruns and core 1 load every 2 s.

## Tests on the PC

`python test/analyse.py` builds the `dsp/` code for the PC, runs it and compares it with the JS engine
(needs a C compiler, node, numpy, scipy, matplotlib). Results on 16 Dec 2026:

| Check | Result |
| --- | --- |
| Wet level against engine.js calibration (pink noise) | plate 0.99, hall 1.00 |
| T60 250 Hz / 1 kHz / 4 kHz, plate (JS / firmware) | 2.77 / 2.78 / 2.24 s, 2.77 / 2.77 / 2.26 s |
| T60, hall (JS / firmware) | 2.72 / 2.86 / 1.95 s, 2.72 / 2.86 / 1.95 s |
| Maximum decay, full-scale noise then silence | both decay, nothing runs away |
| Idle floor with the codec's -95 dBFS input noise | -86 dBFS (JS float: -100). The cost of 16-bit delay lines |
| Delay time, free and synced (120 BPM, 1/8) | exact to the sample; ping-pong right side at twice the time |
| Effect switch with audio running, LEVEL fully CCW | fades, loads, fades in; CCW = digital silence |

![Decay after the music stops: firmware against the listening-test engine](test/decay_comparison.png)

## Listen before the board exists

`firmware/dsp-brick/sim/firmware_listening_test.html` runs this firmware's audio code (compiled to WebAssembly)
inside a model of the board; `sim/render_demos.py` renders WAV demos. See `firmware/dsp-brick/sim/README.md`.

## To do on the first board

1. Codec: register read-back passes, BCLK 2.4 MHz and LRCK 48 kHz on a scope, audio through.
2. Polarity and level: the wet should add in phase (the two analog inversions cancel, `dsp/fx_engine.c`).
3. Core 1 load on the UART for the hall (expected about 55 %); no overruns.
4. Save a setting with audio running: no dropout (proves core 1 is RAM-only, `src/settings.c`).
5. Measure the ADC -> DAC latency (OI-15 in `docs/open-items.md`).
6. Address assignment with the control brick (RP2350B), once its firmware exists.

Known limits: the idle noise floor (above); TONE / DECAY / knob 4 have no panel labels yet; the LED's tempo
flash follows the rate, not the beat phase.
