# DSP brick (reverb brick): design description

| Doc | Board revision | Status | Date |
| --- | --- | --- | --- |
| DES-DSP | schematic rev 0.2 (`kicad/reverb/reverb.kicad_sch`, A3; netlist `kicad/reverb/reverb.net`) | Schematic ERC clean, design-review fix applied; layout next | 18 Dec 2026 |

A general effect brick: RP2040 + ES8388, 4 knobs, 2 DIV buttons, 1 LED. The effect is the firmware (reverb first;
delay / echo, chorus, flanger, shimmer, bitcrusher, ...). Requirements DSP-, AUD- in
[requirements](../requirements.md); interfaces [ICD-1](../interfaces/ICD-1-brick-connector.md),
[ICD-2](../interfaces/ICD-2-brick-mechanics.md), [ICD-3](../interfaces/ICD-3-dsp-brick-i2c.md). Rationale:
[ADR-005](../decisions/ADR-005-analog-dry-path.md), [ADR-007](../decisions/ADR-007-dsp-brick-rp2040.md).
Firmware: `firmware/dsp-brick` (README there). Listening test: `kicad/reverb/simulation/reverb_listening_test.html`.

## 1. Function and panel

| Knob 1 | Knob 2 | Knob 3 | Knob 4 | DIV buttons | LED |
| --- | --- | --- | --- | --- | --- |
| LEVEL | TONE | DECAY | KNOB 4 (set by the effect) | DIV- / DIV+: pre-delay division; short press of both = plate / hall; hold both 2 s = effect select | GP25 |

- **One firmware holds every effect** (16 MB flash); nothing is reflashed to change the effect. Gesture: hold both
  DIV buttons 2 s = effect select, DIV- / DIV+ step, a pause confirms; the wet fades out and in; the choice is kept
  in flash. A short press of both = plate / hall (reverb).
- **Which effect is on:** in a stack the control brick's display shows a short name (`rEv`, `dLY`, `Cho`, `FLG`)
  while selecting and briefly after any DIV press (reported over I2C). Standalone: blink code on the LED, N blinks =
  effect N after every change and at power-up; then the LED returns to its normal use.
- **Standalone:** runs from its own knobs, does not wait for the stack's I2C master; SEL1 pull-down R51, so it boots
  at its default address.
- Panel labels: the knobs mean different things per effect; generic labels or a per-effect printed insert (to
  decide with the panel).
- Effects that ADD a wet signal fit best. Effects that must REPLACE the dry (a true phaser, tremolo, wah) only
  approximate: the ADC -> DAC latency (to measure, probably under 1 ms) puts a fixed comb filter on wet + dry.

## 2. Audio

Per channel, two NE5532 stages on 12 V around VBIAS (VIN / 2, R2 / R3 with 2 x 10 uF):

- **Input:** 10 uF + 22 k (|| 100 k to GNDA = 18 k).
- **Stage 1:** inverting buffer (22 k / 22 k).
- **Stage 2:** inverting summer of the dry (22 k) and the wet, feedback 22 k: out = in - wet, so the dry passes at
  unity and not inverted.
- **Output:** 10 uF + 470 ohm with 100 k to GNDA.
- **Codec feed:** stage 1 output -> 10 k -> node -> 10 k to **GNDA** (not VBIAS), node -> 1 uF -> ES8388 LIN1 /
  RIN1 (20 k input): x 0.40, so the codec's 1 V rms full scale is reached at +10 dBu.
- **Wet:** LOUT1 / ROUT1 -> 2.2 uF -> 10 k into stage 2 (x 2.2): DAC full scale (1 V rms) = +9.1 dBu at the output,
  so a wet equal to the dry is possible up to +9 dBu. Cost: DAC noise at the output -87 dBu instead of -94 dBu
  (ES8388 DAC SNR 96 dB, datasheet rev 5.0).
- Stages clip at about +10.8 dBu (NE5532 swing on 11.6 V).
- Simulated results (dry gain and phase, wet corner, crosstalk): [analyses](../verification/analyses.md#3-audio-path).

## 3. Codec: ES8388

- Datasheet rev 5.0. USB mode, codec as I2S master, MCLK 12 MHz from the RP2040's GPOUT0 (its crystal),
  fs = 48 kHz = MCLK / 250. BCLK = MCLK / 5 = 2.4 MHz, set by the firmware (register 8; the automatic setting would
  give BCLK = MCLK = 12 MHz, too fast for a PIO slave). One LRCK for ADC and DAC.
- 33 ohm series resistors on MCLK, BCLK, LRCK, DSDIN, ASDOUT, each at the end that drives its line: at the codec for
  BCLK, LRCK and ASDOUT, at the RP2040 for MCLK and DSDIN.
- I2C address 0x10 (CE low) on the RP2040's own I2C1 (GP2 / GP3, 2.2 k pull-ups).
- DVDD / PVDD from +3V3, AVDD / HPVDD from +3.3VA (10 ohm + 10 uF). VREF, ADCVREF, VMID 10 uF each.
  LIN2 / RIN2 / LOUT2 / ROUT2 unused.

## 4. Processor: RP2040

- Raspberry Pi hardware design rules. 12 MHz crystal X322512MSB4SI (20 pF load: 33 pF caps, 1 k on XOUT),
  W25Q128JVSIQ 16 MB flash (JLCPCB Basic), core 1.1 V from its own regulator, RUN 10 k pull-up, USB not used, JP1
  solder jumper = boot without flash (not needed with SWD).
- Runs at 200 MHz (supported since Pico SDK 2.1.1, core at 1.15 V): about 4170 cycles per sample per core at
  48 kHz (2770 at 133 MHz); the hall reverb needs about 2200. 2 x Cortex-M0+, no FPU: fixed point.
- 264 KB SRAM: about 0.7 s of stereo 16-bit delay after a reverb tank; the flash cannot hold delay lines.

| RP2040 pin | Use |
| --- | --- |
| GP0 | UART TX to the debug header |
| GP2 / GP3 | codec I2C (I2C1) |
| GP4 / GP5 | stack I2C slave, 0x30 by default (I2C0), through Q1 / Q2 BSS138 to the 5 V bus, 10 k pull-ups on the 3.3 V side |
| GP6 | own SEL1 from J1.22 through R50 10 k, R51 15 k to GND (5 V -> 2.9 V, 3.15 V at 5.25 V): address assignment |
| GP12 / GP13 | DIV- / DIV+ buttons SW1 / SW2 to GND, internal pull-ups |
| GP18 / GP19 / GP20 / GP22 | I2S BCLK, LRCK, DSDIN (to the codec), ASDOUT (from the codec): PIO |
| GP21 | GPOUT0: 12 MHz master clock to the codec |
| GP25 | LED (0805 red, 1 k) |
| GP26 / GP27 / GP28 / GP29 | ADC: LEVEL, TONE, DECAY, KNOB 4 (RV4, at (43, 45.5)); CTR 50 k B, 100 nF at each input |
| GP1, GP7-GP11, GP14-GP17, GP23, GP24 | free; USB pins unused |

## 5. Power and ground

- VIN -> L78M05 -> AMS1117-3.3. Load about 80 mA at most: L78M05 about 0.5 W (copper under its tab), AMS1117
  0.14 W. NE5532s on VIN.
- AMS1117 with ceramic output capacitors only: check stability on the first boards (OI-24).
- GNDA (audio, codec analog, op-amps, VBIAS) and GND (digital) joined at one point, NT1, under the codec.

## 6. Brick connector and standalone option

- J1 header (left), J2 socket (right), every bus line passed through, SEL shifted, own SEL1 to GP6. R10 / R11 1 k on
  the ladder (position count). DIV buttons are NOT on BTN: the RP2040 reads them and reports presses over I2C.
- **Standalone option** (boxed "STANDALONE ONLY" on the sheet, DNP): J4 FX IN and J5 FX OUT (PJ-307, C2939173) on
  CHAIN_L/R_IN and CHAIN_L/R_OUT, sleeves on GNDA; J6 DC jack (C381116) -> D2 SS14 (C2480, assembled on every board)
  -> +12V. Fit the left-wall cover when J1 is fitted on a standalone build.

## 7. Programming and debug

- **SWD only.** J3 1x4 (GND, SWCLK, SWDIO, UART TX), flashed with a Raspberry Pi Pico as probe. Place J3 at the rear
  edge behind a small slot in the case: plug in the probe, flash, unplug, without opening the brick (layout).

## 8. Manufacturing

Economic PCBA, top side. Extended: RP2040, ES8388 (2 x 3.07 USD per order); BSS138 and 0603 15 nF are Preferred (no
fee). Hand-soldered: J1, J2, J3, the four pots; J4-J6 for a standalone build. From its BOM (16 Dec 2026): 99 SMD
parts, 317 joints. See [manufacturing](../manufacturing.md).

## 9. Layout constraints

- PCB 59 x 95, positions per [ICD-2](../interfaces/ICD-2-brick-mechanics.md#4-effect-brick-pcb-59-x-95).
- Standalone jacks at x = 18 / 31 behind the rear pots: check clearance to the pot bodies (about 2 mm on paper),
  and the DC jack at x = 44 against the peg bosses (OI-12).
- I2S series resistors at the driving ends (section 3). NT1 under the codec.
