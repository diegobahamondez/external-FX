# Design analyses

| Doc | Revision | Date |
| --- | --- | --- |
| VER-AN | 1.0 | 18 Dec 2026 |

Calculations, simulations and emulations that support the requirements. Each entry says how it was done and what
remains to confirm on hardware ([test plan](test-plan.md)). Requirement IDs refer to
[requirements](../requirements.md).

## 1. Brick connector, electrical

Research 16 Dec 2026 ([ADR-002](../decisions/ADR-002-brick-connector.md), full record in
`../decisions/attachments/connector-research_2026-12-16.md`).

| Check | Result |
| --- | --- |
| Contact resistance | about 20 mOhm per contact; worst path 6 joints into a 10 k load: about -0.0002 dB |
| Crosstalk | CLK_COUNT (pin 19) is 12.7 mm from the audio pins with 2 GND pins between: about 0.5 mV against a 1.1 V line peak. Even 1 pF of direct adjacency would give only about 23 mV edge spikes |
| Grounding | audio pins 1 / 3 / 5 / 7 alternate with GNDA 2 / 4 / 6 / 8: each signal has its own return pin |
| Current | VIN on 2 pins at about 3 A each; the stack draws under 1 A |

## 2. Ladder and stack size

Analysis 16 Dec 2026, revised for +3V3 on 17 Dec 2026 (BUS-005). Sense resistor 4.7 k, 1 k + 1 k per brick, 1 %.

- 1-5 bricks: the brick count reads 51 ADC counts apart or more, adjacent buttons 70 counts or more; 1 % tolerance
  moves a node by under 0.1 V.
- Ratiometric (sense resistor from the ADC reference): with a 5 V-fed sense resistor and two separate 5 V
  regulators, a 4 % difference moved the 5-brick reading by 28 counts against a 52-count gap to 4 bricks.
- BTN filter: 1 M || 10 nF (10 ms). With 100 nF (100 ms) the released level slid through the lower buttons' windows
  (about 11 ms each) and could read as phantom presses.
- To confirm on the prototype, with debounce: OI-6.

| Part of the bus | Limit |
| --- | --- |
| SEL1-SEL5 | **5 bricks**: a 6th brick receives no SEL line |
| LADDER / BTN | about 10 bricks; at 8 bricks the count is 25 ADC counts apart, adjacent buttons 49 counts |
| CHAIN / RET audio | no practical limit from the joints (see 4 for the output loading) |
| VIN | 5 bricks at 100-150 mA is under 1 A; the DC adapter sets the budget |
| I2C | addresses per brick type; DSP bricks by position |
| Width | 100 + 5 x 64 + 18 = 438 mm with 5 bricks |

## 3. Audio path

The DSP brick; the control brick's master effect is the same circuit. Simulated in ngspice with ideal op-amps and the schematic's values, 16 Dec 2026 (AUD-003, AUD-004, DSP-005).

| Quantity | Result |
| --- | --- |
| Dry gain, 50 Hz-20 kHz | 0 dB, 0 degrees |
| Dry at 20 Hz | -0.04 dB, 7 degrees |
| Dry into a 10 k load from the 470 ohm | -0.4 dB |
| Clipping | about +10.8 dBu (NE5532 swing on 11.6 V, from its datasheet) |
| Codec feed | x 0.40 (x 0.38 at 20 Hz): codec full scale (1 V rms) at +10 dBu |
| Wet gain / corner | x 2.20 (DAC full scale = +9.1 dBu at the output; with the earlier 22 k the wet clipped above +2.2 dBu), corner 7.9 Hz (-0.5 dB at 20 Hz); dry still x 1.000 |
| DAC noise at the output | -87 dBu (x 2.2 wet gain; -94 dBu with the earlier 22 k) |
| L-to-R crosstalk, divider to VBIAS (rejected) | -29.5 dB at 20 Hz, -43 dB at 100 Hz, -63 dB at 1 kHz |
| L-to-R crosstalk, divider to GNDA (built) | none in the simulation; the op-amp sees 20 k more DC load |

Listening tests: `kicad/reverb/simulation/reverb_listening_test.html` (reverb engine),
`firmware/dsp-brick/sim/firmware_listening_test.html` (the firmware itself, compiled for the PC).

## 4. Loop gain through a full stack

Calculation 18 Dec 2026, not yet measured (AUD-005, [ICD-4](../interfaces/ICD-4-mixer.md)). Each brick's 470 ohm
output drives the next input of 22 k || 100 k = 18.0 k; the last stage (control brick) drives the mixer's return,
assumed 10 k (not published).

$$20\log_{10}\frac{18.0}{18.0 + 0.47} = -0.22\ \text{dB per joint},\qquad 20\log_{10}\frac{10}{10 + 0.47} = -0.40\ \text{dB at the mixer}$$

| Effect bricks | Loop gain (full Wet) | Mix at the centre of Dry/Wet (linear split) |
| --- | --- | --- |
| 0 | -0.40 dB | -0.20 dB |
| 1 | -0.62 dB | -0.31 dB |
| 3 | -1.07 dB | -0.52 dB |
| 5 | -1.52 dB | -0.73 dB |

- Low frequencies: about 7 degrees per stage at 20 Hz; with 6 stages (5 bricks + master effect) the centre-position
  sum loses about 0.6 dB at 20 Hz and 0.15 dB at 40 Hz. Negligible above about 40 Hz.
- Possible fix (OI-25, not applied): stage-2 feedback 22.6 k (E96) instead of 22 k on every brick gives
  20 log10(22.6 / 22) = +0.23 dB, cancelling one 18 k load; the wet rises by the same amount. The control brick's
  value depends on the mixer's measured return impedance.

## 5. Power

| Item | Estimate |
| --- | --- |
| Control brick +5V load | about 110 mA: L78M05 (11.6 V - 5 V) x 0.11 A = 0.73 W (OI-21) |
| Control brick +3V3 load | about 130 mA, display backlight included; AMS1117 (5 V - 3.3 V) x 0.13 A = 0.22 W |
| Control brick from +12V | about 0.18 A |
| DSP brick | about 80 mA from VIN; L78M05 about 0.5 W, AMS1117 0.14 W |
| Stack with 5 DSP bricks | about 0.7 A through the control brick's diode: SS14 (1 A) about 0.3 W in SMA; SS34 (3 A) gives margin (OI-23) |

To measure on the prototype.

## 6. Master effect on one RP2350 core

Emulated 17 Dec 2026 (CTL-010): the DSP brick's own compiled code (`firmware/bench-pico2`, heaviest knob settings)
run in the Unicorn emulator as a Cortex-M33 (`firmware/bench-pico2/tools/emulate.py`), instructions counted and
converted to cycles with the M33 timings. Results: `firmware/bench-pico2/emulation-results.txt`.

| Effect | Instructions per frame | Cycles per frame | Share of one core at 150 MHz |
| --- | --- | --- | --- |
| reverb hall | 1318 | 1290-1723 | 41-55 % |
| reverb plate | 656 | 587-847 | 19-27 % |
| delay stereo / ping-pong | 179 | 169-226 | 5-7 % |

All of it runs from SRAM. Not modelled: SRAM contention from the other core and DMA, interrupts: count +-25 %; even
then the hall stays under about 70 %. The DSP brick's RP2040 core runs the same hall at about 53 % at 200 MHz. To
confirm on a Pico 2 with `firmware/bench-pico2/bench_pico2.uf2` (OI-18).

## 7. Display module fit and height

From the HS20S010B drawing, 18 Dec 2026 (`docs/reference/HS20S010B_C5329586.pdf` p.6, `img/HS20S010B_drawing.png`).
The hole spacing across the short side is not dimensioned: 30.2 mm was measured off the drawing (+-0.2 mm). Confirm
the holes, their diameter (drawn 3.2 mm) and the thickness with a module in hand (OI-30).

![HS20S010B drawing](img/HS20S010B_drawing.png)

- **Module, seen from above with the header edge to the left** (ICD-2 coordinates, left edge at x = 14.5, front
  edge at y = 48.0): PCB 63.2 x 36.2; holes 3.0 mm in from each edge, 57.2 x 30.2 apart; header row 2.0 mm in from
  the left edge, pin 1 6.67 mm from the front edge; glass 51.8 mm long from 5.94 mm; visible area 40.86 x 30.6 from
  8.04 mm (x) and 2.5 mm (y), so centred at (43.0, 65.8).
- **Height:** module 2.5 mm at most (PCB 1.2 mm). On 7 mm standoffs the glass top is at 9.5 mm, the panel underside
  (ICD-2 section 3). Parts under the module 6 mm at most.
- **Header:** plastic on the control PCB (2.5 mm), short pins through it (1.4 mm below, within the 2 mm rule); the
  module's PCB spans 7.0-8.2 mm, so the pins need more than 6.7 mm above the plastic: a long-pin header, trimmed.
- **Encoder** at (86, 46): bushing (7 mm) from x = 82.5 and body from x = 80, the module ends at x = 77.7. The
  front-right standoff H5 at (74.7, 51.0) with a 5 mm hex (2.9 mm to its corners) leaves about 0.3-0.6 mm to the
  encoder's nearest 2 x 2 mm pin pad (2.5 mm off the shaft): tight, check in the layout.
- **RCA jacks** (bodies under the PCB from y = 85.5): the rear standoff screws (M2.5 pan head 4.5 mm) reach y = 83.5.
- **Backlight:** the module feeds its 4 LEDs from VCC through 10 ohm and an S8050. From +3V3, about
  (3.3 V - 0.15 V - 2.85 V) / 10 ohm = 30 mA (20-40 mA with the LEDs' and transistor's spread), against 80 mA typical
  in the datasheet: dimmer, to judge on the bench (OI-30). The bare-panel design gave 42 mA from +5V.

## 8. BPM detector filter

Simulated at 5 V, 17 Dec 2026 (the response does not depend on the supply; CTL-001): -1 dB at 60 Hz, -3 dB at
120 Hz, -19.5 dB at 300 Hz, -51 dB at 1 kHz. On +3V3 the swing is about 0.5 V peak at 0 dBu in.

## 9. DSP brick processing headroom

RP2040 at 200 MHz: about 4170 cycles per sample per core at 48 kHz (2770 at 133 MHz); the hall reverb needs about
2200. 264 KB SRAM: about 0.7 s of stereo 16-bit delay after a reverb tank.
