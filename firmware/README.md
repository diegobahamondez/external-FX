# Firmware

| Folder | Runs on | What it is |
| --- | --- | --- |
| [control-brick](control-brick/) | RP2350B, control brick | Tempo detection, tap, display, bus master, master effect, USB-C updates |
| [dsp-brick](dsp-brick/) | RP2040, DSP brick | Reverb and delay engine, knobs, I2C slave of the control brick |
| [echo_v1_uno](echo_v1_uno/) | Arduino UNO / Mega 2560 with the echo v1 | Tap tempo and closed-loop delay sync, TM1637 display |
| [bench-pico2](bench-pico2/) | Raspberry Pi Pico 2 | Master-effect benchmark for the RP2350 |

The Pico SDK projects need the Raspberry Pi Pico SDK 2.1.1 or later; each folder's README says how to build it.
Ready-made `.uf2` files are attached to the GitHub releases.

License: [PolyForm Noncommercial 1.0.0](LICENSE.md).
