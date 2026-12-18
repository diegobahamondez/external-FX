# Control brick firmware (RP2350B)

Firmware for the control brick, `kicad/control` (schematic rev 0.6). Design: `docs/design/control-firmware.md`.
C, Raspberry Pi Pico SDK 2.1.1 or later.

State on 18 Dec 2026: version 0.1. Builds for the RP2350B with no warnings; the portable parts (tempo detection,
tap, ladder, PT2399 servo, encoder, master effects) pass their host tests; the screens render on the PC with the
firmware's own drawing code. Not run on hardware yet.

## Files

| File | What |
| --- | --- |
| `boards/fx_control_brick.h` | SDK board file: RP2350B, 16 MB flash, UART1 TX on GPIO36, slow crystal start-up |
| `src/board.h` | pins, from the netlist |
| `src/main.c` | start-up, main loop, knobs, actions (TAP, SYNC, AUTO, nudge, rescan) |
| `src/audio.c` | core 1: I2S (the DSP brick's PIO program), input gate, engine; audio clock for core 0 |
| `src/master.c` | master effect from core 0: settings -> engine, engage, beat clock to core 1 |
| `src/sampler.c` | 2 kHz interrupt: ADC (BPM, LADDER, BTN), encoder, buttons |
| `src/bus.c` | brick bus: discovery, DSP bricks (ICD-3), PT2399 servo on CLK_COUNT, SEL / SYNC_OFF |
| `src/ui.c`, `src/gfx.c`, `src/display.c`, `src/fonts.c` | screens and menus, band drawing, ST7789 driver, fonts |
| `src/settings.c` | settings in the last flash sector |
| `logic/` | portable, host-tested: `bpm_detect`, `tempo`, `ladder`, `pt_servo`, `input` |
| `fx/` | portable master effects: `fx_filter`, `fx_repeat`, `transport` (beat clock to core 1), `master_table` |
| `../dsp-brick/dsp/`, `../dsp-brick/src/es8388.c`, `../dsp-brick/src/i2s_duplex.pio` | shared with the DSP brick, unchanged: engine, echo, reverb, codec, I2S |
| `tools/make_fonts.py` | regenerates `src/fonts.c` (DejaVu, from matplotlib) |
| `tools/check_ram.py` | fails if anything core 1 runs is in flash |
| `test/run_tests.py`, `test/host_tests.c` | host tests; `test/bpm_tracking.png` |
| `test/ui_preview.py`, `test/ui_preview.c` | renders the screens to `test/ui_*.png` |

## Build and flash

```
powershell -File firmware/control-brick/build.ps1
```

Uses the tools in `.tools` (Arm GNU 14.2, CMake, Ninja, Pico SDK; fetch once with `.tools/get-arm-toolchain.ps1`).
It builds `pioasm` once with the zig in `.tools`, then the firmware, writes `firmware/control-brick/control_brick.uf2`
and runs the RAM check.

Flash through J7 with a Raspberry Pi Pico running debugprobe (GND, SWCLK, SWDIO):

```
openocd -f interface/cmsis-dap.cfg -f target/rp2350.cfg -c "adapter speed 5000" -c "program firmware/control-brick/build/control_brick.elf verify reset exit"
```

UART log on J7 pin 4 (GPIO36, 115200 baud): codec, stack scan, and every 5 s the tempo, detector, audio blocks,
overruns, core 1 load, ladder reading and I2C errors.

## Tests on the PC

```
python firmware/control-brick/test/run_tests.py    # needs zig in .tools (or CC=...), matplotlib for the plot
python firmware/control-brick/test/ui_preview.py   # needs Pillow
```

## To do on the first board

1. SWD, crystal start-up (`PICO_XOSC_STARTUP_DELAY_MULTIPLIER`), UART log.
2. Display: image the right way round and colours (`display.c`: MADCTL, `DISP_BGR`, INVON); backlight PWM.
3. Encoder direction (`ENC_REVERSE` in `src/board.h`), buttons, LEDs.
4. Codec read-back, BCLK 2.4 MHz / LRCK 48 kHz, master effect audible; core 1 load per effect in the Info menu.
5. Save a setting with audio running: no dropout.
6. Ladder readings with 0-5 bricks (Info menu), DIV buttons, "NO END CAP".
7. BPM detection on real music, each range; TAP; HOLD with the mixer at Dry.
8. With bricks: DSP address assignment, events, tempo; PT2399 clock count and servo (scope CLK_COUNT edges).

On a Pico 2 (RP2350A) the pins above GPIO29 do not exist: use an RP2350B board with all 48 GPIO, or remap
`src/board.h` for the parts being tried.
