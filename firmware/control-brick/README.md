# Control brick firmware (RP2350B)

Firmware for the control brick, `kicad/control` (schematic rev 0.8). Design: `docs/design/control-firmware.md`.
C, Raspberry Pi Pico SDK 2.1.1 or later (with its TinyUSB submodule).

State on 19 Dec 2026: version 0.3. Builds for the RP2350B with no warnings; the portable parts (tempo detection,
tap, ladder, PT2399 servo, encoder, master effects, beat repeat in the PSRAM) pass their host tests; the screens
render on the PC with the firmware's own drawing code. Not run on hardware yet.

0.2: the 8 MB PSRAM (U9, rev 0.8) is mapped and the beat repeat records into it: slices up to 4 bars (1 / 2 / 4 BAR
after 1/2 on the encoder), FREE up to 4 s, starting on the next bar. The beat clock's anchor is now the 4-bar
phrase start, which also fixes synced grids longer than a beat (0.1: the repeat never started at 1/2 and the
filter's long sweeps restarted every beat). Without PSRAM it falls back to 0.9 s of SRAM.

0.3: the rest of rev 0.8. Bypass relay K1 (closes once the end cap is there and PWR_OK has been high for 4 s, opens at
once without them and before a reset), PWR_OK interrupt with a power-fail settings save (settings now in 32 page
records over two sectors, so that save is one page program), 2 s watchdog with a crash lockout, FX ON button and
LED (the encoder click no longer switches the effect), USB-C: console, reset to BOOTSEL for updates, D+ pull-up
only with VBUS present.
26 Dec 2026: K1's start-up wait is `BYPASS_SETTLE_MS` 4000 counted from PWR_OK going high (was 1.5 s after reset), so
that C40 / C42 have bled through R50 / R60 before K1 closes, also after a 12 V sag that does not reset the chip (no
thump into the mixer; `docs/control-rev08-remaining-work.md` 1.1).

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
| `src/settings.c` | settings as page records in the last two flash sectors; power-fail save (holds core 1 off the PSRAM while it writes) |
| `src/power.c`, `logic/bypass.c` | bypass relay K1, PWR_OK interrupt, watchdog and crash lockout; the relay decision is portable and host-tested |
| `src/usb.c` | USB-C: VBUS_DET -> D+ pull-up, CDC console commands (`status`, `save`, `reboot`, `bootsel`) |
| `src/psram.c` | PSRAM APS6404L on QMI CS1 (GPIO0): reset, ID, QPI, 75 MHz timing, boot test, restore after flash writes |
| `logic/` | portable, host-tested: `bpm_detect`, `tempo`, `ladder`, `pt_servo`, `input`, `bypass` |
| `fx/` | portable master effects: `fx_filter`, `fx_repeat`, `transport` (beat clock to core 1, phrase anchor), `master_table` (+ the repeat's bar divisions, `master_fx.h`), `bigmem` (PSRAM regions and the flash-write hold) |
| `../dsp-brick/dsp/`, `../dsp-brick/src/es8388.c`, `../dsp-brick/src/i2s_duplex.pio` | shared with the DSP brick, unchanged: engine, echo, reverb, codec, I2S |
| `tools/make_fonts.py` | regenerates `src/fonts.c` (DejaVu, from matplotlib) |
| `tools/check_ram.py` | fails if anything core 1 runs is in flash |
| `test/run_tests.py`, `test/host_tests.c` | host tests; `test/bpm_tracking.png` |
| `test/settings_test.c`, `test/stub_flash/` | the settings store on a simulated NOR flash (run by `run_tests.py`) |
| `test/ui_preview.py`, `test/ui_preview.c` | renders the screens to `test/ui_*.png` |

## Build and flash

```
powershell -File firmware/control-brick/build.ps1
```

Uses the tools in `.tools` (Arm GNU 14.2, CMake, Ninja, Pico SDK; fetch once with `.tools/get-arm-toolchain.ps1`).
It builds `pioasm` once with the zig in `.tools`, then the firmware, writes `firmware/control-brick/control_brick.uf2`
and runs the RAM check.

**Update over USB-C** (CTL-012; the 12 V must be plugged in, VBUS powers nothing):

- with the firmware running: `picotool load -x firmware/control-brick/control_brick.uf2 -f` (the SDK's reset
  interface restarts it into BOOTSEL first), or type `bootsel` in the console, then copy the UF2 to the RP2350 drive;
- a blank or crashed board: hold BOOT (pinhole, SW5) while plugging in the 12 V, then copy the UF2.

Any of these resets the chip, and K1 drops to bypass (the mixer hears its own send) until the new firmware has
started.

First board, or no USB: flash through the J7 pads with a Raspberry Pi Pico running debugprobe (GND, SWCLK, SWDIO):

```
openocd -f interface/cmsis-dap.cfg -f target/rp2350.cfg -c "adapter speed 5000" -c "program firmware/control-brick/build/control_brick.elf verify reset exit"
```

Log on the USB console (CDC serial, any baud) and on J7 pin 4 (UART, GPIO36, 115200 baud): watchdog resets,
PSRAM, codec, stack scan, and every 5 s the tempo, detector, audio blocks, overruns, core 1 load, ladder reading and
I2C errors. Console commands: `status` (relay, PWR_OK, master effect, settings), `save`, `reboot`, `bootsel`.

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
9. PSRAM (test plan 3.12): `psram: APS6404L 8 MB, SCK 75 MHz` in the log; beat repeat at 1/2 and 1-4 BAR on the
   bar; a settings change while it loops waits for it to stop ("in use" in the Info menu), then saves without a
   dropout and the repeat still works. If the boot test fails, try `RXDELAY` 2 in `src/psram.c`.
10. Relay, power fail, FX ON, USB (test plan 3.13): K1 clicks in about 4 s after power-up with the end cap, out
    at once when the end cap is pulled and back 1 s after it returns; no thump into the mixer either way. Pull the
    12 V: `status` after power-up shows the PWR_OK fall, a setting changed just before is kept; scope PWR_OK and
    +3V3 (the save needs about 3 ms above 2.7 V). FX ON and its LED. USB: enumerates only with the cable in,
    console, `picotool load -x ... -f` updates. A stuck main loop (debugger halt with the watchdog not paused, or
    a test build) drops K1 in 2 s; three in a row show "FAULT: BYPASS".

On a Pico 2 (RP2350A) the pins above GPIO29 do not exist: use an RP2350B board with all 48 GPIO, or remap
`src/board.h` for the parts being tried. A board without PSRAM on GPIO0 runs with the 0.9 s SRAM repeat
(Pimoroni Pico Plus 2 has its PSRAM on GPIO47, which is PWR_OK here: build with `PIN_PSRAM_CS` 47 and
`BOARD_HAS_PWR_OK=0` to try it). Without U10 on GPIO47, build with `BOARD_HAS_PWR_OK=0`, or the firmware sees a
failing 12 V and never saves its settings.
