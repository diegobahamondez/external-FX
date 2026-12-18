# Pico 2 benchmark: can one RP2350 core run the DSP brick's effects?

Open item 18 of `docs/stack-interface.md`. Runs the DSP brick's own `firmware/dsp-brick/dsp/` code, unchanged,
through `fx_engine_process()` in 32-frame blocks (as its core 1 interrupt does) on one Cortex-M33 of a Pico 2, and
counts cycles per stereo frame with the core's SysTick at the processor clock.

## Run it

1. Hold BOOTSEL, plug the Pico 2 in, drop `firmware/bench-pico2/bench_pico2.uf2` on the RP2350 drive.
2. Open the new COM port in any serial terminal (PuTTY, Arduino serial monitor, VS Code; baud does not matter).
3. Wait about 25 s (LED toggles at each run). The report then repeats every 5 s; copy it into the open item.

Nothing else is needed: no codec, no display, no wiring.

## What it measures

| Run | Settings |
| --- | --- |
| reverb plate, reverb hall, delay stereo, delay ping-pong | LEVEL, DECAY / FEEDBACK and PRE-DELAY / TIME at maximum, TONE mid; white noise at about -12 dBFS |
| idle / busy | core 1 asleep, or copying 32 kB blocks around SRAM nonstop (harsher than display traffic) |

Columns: min / mean / max cycles per frame over 3 s of audio after 1 s of warm-up, max as % of the budget at the
running clock (150 MHz default: 3125 cycles per frame at 48 kHz), `derive` = cycles of one
`fx_engine_set_controls()` (the float knob maths), and the wet level as proof the effect ran.

Read the **max** of the **busy** row: a block that overruns is a click. Leave margin for the I2S DMA interrupt,
the level smoothing of the master effect's own structure (out = in - wet) and anything the control brick adds.

The code is the M0+ fixed-point version. It is not tuned for the M33's DSP instructions or FPU, so this number is
an upper bound on what the RP2350 needs for the same sound.

## Build

`build.ps1` uses the portable tools in `.tools` (fetch them once with `.tools/get-arm-toolchain.ps1`: Arm GNU
14.2, CMake 3.31, Ninja, the SDK's TinyUSB submodule). picotool is switched off (`PICO_NO_PICOTOOL`);
`tools/elf2uf2.py` writes the UF2 (family RP2350-ARM-S), the IMAGE_DEF block is the SDK's own from crt0.

Built with `PICO_USE_SW_SPIN_LOCKS=0` (17 Dec 2026 review): `dsp/fx_engine.c` claims its lock by reading a
hardware spinlock register, and with the RP2350's default software spinlocks `fx_engine_load()` would wait forever
(no report at all). The control brick firmware must port that lock to the SDK's `spin_*_unsafe()` calls instead.

## Without a Pico 2: emulated estimate

`tools/emulate.py` runs the same compiled code in the Unicorn emulator as a Cortex-M33 and converts the executed
instructions to cycles with the M33's instruction timings (low and high estimate). Build the emulator variant first
(`-DBENCH_EMU=ON` into `build-emu`: same audio code, double maths without the DCP coprocessor), then
`python firmware/bench-pico2/tools/emulate.py`. Result of 17 Dec 2026 in `emulation-results.txt`: hall reverb
1290-1723 cycles per frame = 41-55 % of one core at 150 MHz, plate 19-27 %, delays about 6-7 %. Not modelled: SRAM
contention, interrupts; count it as +-25 % until the chip confirms it.
