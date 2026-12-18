# Control brick: design description

| Doc | Board revision | Status | Date |
| --- | --- | --- | --- |
| DES-CTL | schematic rev 0.3 (`kicad/control/control.kicad_sch`, A2; netlist `kicad/control/control.net`) | Schematic ERC clean; layout next | 18 Dec 2026 |

How the control brick meets its requirements (CTL-, AUD-, PWR- in [requirements](../requirements.md)). Interfaces:
[ICD-1](../interfaces/ICD-1-brick-connector.md) (bus), [ICD-2](../interfaces/ICD-2-brick-mechanics.md) (positions),
[ICD-3](../interfaces/ICD-3-dsp-brick-i2c.md) (DSP bricks), [ICD-4](../interfaces/ICD-4-mixer.md) (mixer). The
schematic is the master for designators and values; this file explains them. Rationale:
[ADR-008](../decisions/ADR-008-control-brick-rp2350b.md), [ADR-009](../decisions/ADR-009-display.md),
[ADR-010](../decisions/ADR-010-control-brick-jacks.md).

## 1. Function

The left end of every stack and the only brick connected to the mixer and to power.

1. **Audio hub:** FX IN (mixer send) -> CHAIN to the bricks; RET from the end cap -> master effect -> FX OUT (mixer
   return). RET input 18 k, FX OUT 470 ohm: the mixer sees the same as from an effect brick.
2. **Power:** 12 V DC jack -> diode -> VIN for the whole stack; its own +5V, +3V3, +1V1.
3. **Tempo:** detects the BPM from FX IN, tap tempo, encoder nudge; sends the tempo to the bricks.
4. **Bus master:** brick count and end cap (LADDER), DIV buttons (BTN), SEL lines, SYNC_OFF, CLK_COUNT, I2C,
   DSP-brick address assignment.
5. **Master effect** between RET and FX OUT: echo-out, filter, beat repeat, reverb, tempo-synced; out = in - wet.
6. **User interface:** display, encoder, TAP / SYNC / AUTO, four LEDs.

Standalone it is a BPM meter / tap tempo with audio passing through: plug the end cap straight into it. No extra
parts (no standalone-only parts on this board).

### Panel and edges

| Kind | Items |
| --- | --- |
| Top face | 2.0 in IPS display, encoder (push), TAP, SYNC, AUTO, LEDs BEAT, SYNC, AUTO, POWER |
| Rear | FX IN L / R, FX OUT L / R (four RCA jacks, under the PCB); SWD header J7 behind a slot |
| Left wall | DC 12 V jack (under the PCB) |
| Right wall | brick connector J2 (socket) and the 2 peg holes |

### Behaviour

| Control or condition | Behaviour |
| --- | --- |
| TAP | sets the tempo; always overrides the detected tempo |
| AUTO | tempo detection on / off |
| SYNC | toggles SYNC_OFF for every brick together (synced or free-running) |
| Encoder | moves through menus and parameters (master effect, DSP bricks, divisions), nudges the tempo; push confirms |
| Display | BPM, the effects in the stack, a brick's division after one of its DIV buttons, DSP effect names, menus |
| LEDs | BEAT (red), SYNC (yellow), AUTO (green) from the firmware; POWER (green) on +5V |
| No end cap | LADDER floats high; the loop is open and FX OUT is silent; the display says "no end cap" (no relay) |
| Nothing at the send (mixer at Dry) | holds the last tempo, locks again within a few beats |
| Boot | SEL lines high until the firmware starts (harmless, [ICD-1](../interfaces/ICD-1-brick-connector.md#5-logic-levels-and-pull-ups)); then DSP-brick address assignment |
| Firmware or codec failure | the dry still passes RET -> FX OUT at unity |

## 2. Processor: RP2350B (U8)

- Raspberry Pi RP2350B, QFN-80, 48 GPIO (LCSC C42415655, Extended). 2 x Cortex-M33 at 150 MHz with single-cycle
  MAC, DSP instructions and FPU, 520 KB SRAM. One core runs the master effect, the other the display, BPM, controls
  and bus. Emulated load: [analyses](../verification/analyses.md#6-master-effect-on-one-rp2350-core).
- Circuit from Raspberry Pi's "Hardware design with RP2350" (`docs/reference/hardware-design-with-rp2350.pdf`,
  RP2350B minimal design): core regulator VREG_LX -> L1 3.3 uH Abracon AOTA-B201610S3R3-101-T (C42411119,
  Extended; polarity dot on the +1V1 side, footprint `fx-parts:L_Abracon_AOTA-B201610S` drawn from its datasheet)
  -> +1V1 = VREG_FB = DVDD; 4.7 uF 0402 on VREG_VIN and on +1V1; VREG_AVDD through 33 ohm + 4.7 uF; 100 nF on each
  supply pin, 10 uF bulk.
- Crystal X322512MSB4SI (12 MHz, JLCPCB Basic, 20 pF load) with 33 pF and 1 k in XOUT, as on the DSP brick, instead
  of Raspberry Pi's ABM8-272-T3 with 15 pF: check start-up on the prototype (OI-22; Pico SDK
  `PICO_XOSC_STARTUP_DELAY_MULTIPLIER`).
- Flash W25Q128JVS 16 MB, BOOT solder jumper on QSPI_SS, RUN 10 k pull-up, USB pins unused.
- SWD + UART TX on J7 (right angle, rear slot), a Raspberry Pi Pico as probe.
- Optional PSRAM APS6404L-3SQR-SN 8 MB (C5333729) on the QSPI bus, GPIO0 = XIP_CS1n with a 10 k pull-up:
  footprint only, **DNP**; fit it for long loops / delays.
- **5 V inputs:** GPIO0-39 are fault tolerant (RP2350 datasheet: 5.5 V max while IOVDD = 3.3 V, 3.63 V while IOVDD
  is down). The ADC pins GPIO40-47 are not. So the 5 V bus (I2C, SEL, SYNC_OFF, CLK_COUNT) connects directly, and
  LADDER, BTN and BPM stay below 3.3 V. At power-up the bus pull-ups (+5V) rise a little before +3V3; the 4.7 k /
  10 k pull-ups limit the current (check, OI-22).

| GPIO | Use |
| --- | --- |
| 0 | PSRAM chip select (XIP_CS1n, optional) |
| 2 / 3 | codec I2C (I2C1), 2.2 k to +3V3 |
| 4 / 5 | brick bus I2C (I2C0) SDA / SCL, 4.7 k to +5V |
| 6-10 | SEL1-SEL5 (open drain) |
| 11 | SYNC_OFF (open drain) |
| 12 / 14 / 15 / 16 / 17 | display RST / SCK / MOSI / DC / CS (SPI1) |
| 13 | CLK_COUNT (PWM6 B input: edge counter) |
| 18-22 | I2S BCLK, LRCK, DSDIN, MCLK (GPOUT0, 12 MHz), ASDOUT |
| 24 | display backlight PWM |
| 25 / 26 / 27 | LEDs BEAT / SYNC / AUTO |
| 28 / 29 / 30 | TAP / SYNC / AUTO buttons |
| 31 / 32 / 33 | encoder A / B / push |
| 36 | UART TX (debug, J7) |
| 37 | reserved: MIDI / sync in |
| 40 / 41 / 42 (ADC0-2) | LADDER, BTN, BPM_ENV |
| 1, 23, 34, 35, 38, 39, 43-47 | free |

## 3. Display

- HS20HS072RX (LCSC C5329582): 2.0 in IPS, 240 x 320, ST7789, 4-wire SPI, 3.3 V logic, outline 51.8 x 36.2 x
  2.05 mm, visible 40.8 x 30.6 mm (`docs/reference/HS20HS072RX_C5329582.pdf`). Fitted by hand.
- J8: Hirose FH34SRJ-12S-0.5SH(50) (C424659, Extended), 12 pins at 0.5 mm, back flip, contacts top and bottom.
  Footprint `fx-parts:Hirose_FH34SRJ-12S-0.5SH_1x12-1MP_P0.50mm_Horizontal` drawn from the Hirose catalog
  (`docs/reference/Hirose_FH34SRJ.pdf`). Panel pin n = J8 pin n. The ZIF takes 20-30 insertions.
- **Tail and pin order:** the tail leaves a short (36.2 mm) edge, roughly centred, 20.7 mm past the outline, 12
  contacts over 6.5 mm. With J8 left of the panel, mouth facing the panel, pad 1 to the rear, the order matches as
  drawn. A tail looping back under the panel into a J8 facing the other way would reverse it (pin n = panel pin
  13 - n). Worked out in [analyses](../verification/analyses.md#7-display-tail-and-pin-order); position and lid
  pocket in [ICD-2](../interfaces/ICD-2-brick-mechanics.md#5-control-brick-pcb-95-x-95).
- The image orientation is a MADCTL setting: the panel may also sit rotated 180 degrees if the layout prefers.
- Backlight: 4 white LEDs in parallel (3.0 V, 80 mA max): 47 ohm 0805 from +5V = about 42 mA, switched by Q1
  AO3400A (Basic) on the cathode side, PWM from GPIO24.

## 4. Controls

- TAP SW1 (10 k pull-up, 1 k to the switch), SYNC SW2, AUTO SW3 (internal pull-ups): TS-1187A.
- Encoder SW4: Alps EC11E15244G1 (C370970), 30 detents / 15 pulses, push switch, 20 mm D shaft; A / B with 10 k
  pull-ups and 10 nF, push with 10 k. Footprint `Rotary_Encoder:RotaryEncoder_Alps_EC11E-Switch_Vertical_H20mm`.
- LEDs BEAT (red), SYNC (yellow), AUTO (green) from GPIO25-27 through 330 ohm (about 4 mA); POWER (green) on +5V.

## 5. Bus side

Per [ICD-1](../interfaces/ICD-1-brick-connector.md); this brick holds the bus's pull-ups.

- I2C on GPIO4 / 5 directly, 4.7 k to +5V.
- SEL1-SEL5 and SYNC_OFF: open drain, 4.7 k to +5V on the pin side, then 1 k to the connector.
- CLK_COUNT on GPIO13 (PWM 6B counts its edges), 10 k to +5V.
- Ladder top R15 4.7 k from **+3V3** (the ADC reference) to LADDER -> GPIO40 / ADC0, C7 100 nF; BTN -> GPIO41 /
  ADC1, R16 1 M to GND, C8 10 nF.
- +5V_REF for the bricks through R14 10 ohm.
- **Tempo to the bricks:** DSP bricks get it over I2C ([ICD-3](../interfaces/ICD-3-dsp-brick-i2c.md), register
  0x20). A PT2399 brick's delay is set through its MCP4725 DAC while SYNC_OFF is low, and measured on CLK_COUNT one
  brick at a time through that brick's SEL (CLK_OFF) line.

## 6. Master effect (RET -> FX OUT)

The DSP brick's audio and codec blocks, copied with their wiring ([DSP brick](dsp-brick.md#2-audio), including the
codec divider to GNDA):

- RET_L / RET_R -> 10 uF + 22 k (|| 100 k) -> NE5532 inverting buffer -> 10 k / 10 k -> 1 uF -> ES8388 LIN1 / RIN1;
  LOUT1 / ROUT1 -> 2.2 uF -> 10 k into the summer -> 10 uF + 470 ohm -> FXOUT_L / FXOUT_R (RCA J4 / J6).
  VBIAS = 12 V / 2. out = in - wet ([ADR-005](../decisions/ADR-005-analog-dry-path.md)).
- ES8388 in USB mode, I2S master, MCLK 12 MHz from GPIO21, address 0x10 on the local I2C1, +3.3VA through 10 ohm.
- Layout: the 33 ohm I2S series resistors at the end that drives each line: at the codec for BCLK, LRCK and
  ASDOUT, at the RP2350B for MCLK and DSDIN.
- Effects: echo-out, filter, beat repeat, reverb, all tempo-synced; they reuse the DSP brick's effect code
  (`firmware/dsp-brick/dsp`).

## 7. BPM detection

- A high-impedance tap on **FX IN**, ahead of the chain: adds nothing to the audio. The Xone:43 does not feed the
  return back into the send (to confirm by ear, OI-26).
- **Circuit:** MCP6002 on +3V3 / GNDA. Stage 1: inverting sum of L and R through 1 uF + 100 k each, feedback
  47 k || 22 nF. Stage 2: unity Sallen-Key 47 k / 47 k, 33 nF / 15 nF (Q 0.74). Around VREF_BPM = 1.65 V; 1 k /
  100 nF into GPIO42 / ADC2.
- Response (simulated at 5 V; filter response does not depend on the supply): -1 dB at 60 Hz, -3 dB at 120 Hz,
  -19.5 dB at 300 Hz, -51 dB at 1 kHz. About 0.5 V peak at 0 dBu in, well inside the rails.
- **Firmware:** samples the ADC at about 1-2 kHz, rectifies and smooths in software, adaptive threshold, averages
  beat intervals; no sensitivity pot. With the mixer at Dry nothing reaches the send: hold the last tempo.

## 8. Power

| Rail | From | Loads |
| --- | --- | --- |
| +12V | DC jack (12 V regulated, centre positive) -> D1 SS14 | VIN for the bricks, NE5532s, L78M05 |
| +5V | L78M05 | bus pull-ups, +5V_REF, POWER LED, display backlight (42 mA), U2 |
| +3V3 | U2 AMS1117-3.3 | RP2350B, flash, codec digital, display logic, MCP6002, LEDs (about 100 mA, estimated) |
| +3.3VA | +3V3 through 10 ohm | codec analog |
| +1V1 | RP2350B internal switching regulator, L1 | RP2350B core |

- Never above 12 V on the DC jack.
- D1 carries the whole stack: control brick about 0.18 A, about 0.1 A per DSP brick, so about 0.7 A with five DSP
  bricks: within its 1 A but about 0.3 W. SS34 (C8678, Basic, 3 A, same footprint) gives margin (OI-23).
- L78M05: about 150 mA on +5V, (11.6 V - 5 V) x 0.15 A = 1.0 W. Generous copper under its tab, or a buck (OI-21).
- U2 has only ceramic output capacitors (10 uF + 100 nF), as on the DSP brick: check for oscillation (OI-24).
- GND and GNDA joined once, at NT1, at the jacks.

## 9. Audio jacks

- J3 FX IN L (CHAIN_L), J5 FX IN R (CHAIN_R), J4 FX OUT L (FXOUT_L), J6 FX OUT R (FXOUT_R); shells on GNDA. CHAIN
  passes straight to the brick connector; RET goes through the master effect.
- Part: Same Sky (CUI) RCJ-013 white for L (LCSC C4992378), RCJ-012 red for R (C4991691); confirm the listings and
  stock before ordering (OI-17). Datasheet `docs/reference/SameSky_RCJ-01_datasheet.pdf` (rev 1.06). Symbol
  `fx-parts:RCA_Jack` (1 = shell, 2 = centre). Footprint `fx-parts:Jack_RCA_SameSky_RCJ-01_Horizontal`, holes from
  the datasheet's recommended layout: shell legs d2.6 at +-5.0 mm, centre d1.7, locating peg d2.6 4.5 mm behind
  (plated, on the shell pad). The jacks hang under the PCB (footprint on the B side).

## 10. Layout constraints

Placement concept in [ICD-2](../interfaces/ICD-2-brick-mechanics.md#5-control-brick-pcb-95-x-95) and
`docs/control-brick-layout-concept.png`. Top-side blocks:

| Block | Zone (x, y) | Contents |
| --- | --- | --- |
| POWER | x 3-26, y 33-49, front-left near the DC jack | SS14, L78M05 with tab copper, AMS1117-3.3, input caps |
| MCU | x 3-24, y 50-90, left-rear | RP2350B, its regulator laid out as the Pico 2, crystal, flash, optional PSRAM, J8 |
| AUDIO | x 26-76, y 50-84, under the display, next to the RCA jacks | ES8388, 2 x NE5532, MCP6002 and their R / C, all SMD under 2 mm |
| Bus parts | x 66-82, y 3-21, left of the socket | SEL / SYNC_OFF 1 k and 4.7 k, I2C 4.7 k, CLK_COUNT 10 k, ladder R14 / R15, C7 / C8, R16 |

- Analog on the rear and right, digital on the left and front. CHAIN / RET / FXOUT run on the bottom layer with a
  GNDA guard from the jacks to the audio block and to socket pins 1-8, along x about 80 (clear of the encoder pins).
  NT1 and a GNDA area sit at the jacks.
- **Copy the Pico 2 core-regulator layout exactly** (Raspberry Pi insists); L1 stays on the MCU side, as far from
  the codec as the board allows.
- The display cradle stands on a few small printed posts between the audio parts.

## 11. Firmware notes

- To write: `firmware` has no control-brick code yet (OI-10). Prototype on a Pico 2 ([test plan](../verification/test-plan.md#1-prototyping-with-a-raspberry-pi-pico-2)).
- `dsp/fx_engine.c` claims its core lock by reading a hardware spinlock register. On the RP2350 the SDK uses
  software spinlocks by default (an RP2350 erratum), and that code then waits forever in `fx_engine_load()`. Port it
  to `spin_try_lock_unsafe()` / `spin_lock_unsafe_blocking()` / `spin_unlock_unsafe()` (same code on the RP2040).
  The Pico 2 benchmark builds with `PICO_USE_SW_SPIN_LOCKS=0` meanwhile.

## 12. Parts that need attention

Extended parts (3.07 USD loading fee each per order): RP2350B, ES8388, AOTA inductor, FH34SRJ; 5 with the PSRAM.
Hand-soldered (through hole): J2 brick socket, J3-J6 RCA, DC jack, J7, encoder, display. The TS-1187A switches and
0805 LEDs are SMD and assembled by JLCPCB.
Full rules and costs: [manufacturing](../manufacturing.md).
