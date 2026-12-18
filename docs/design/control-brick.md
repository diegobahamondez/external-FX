# Control brick: design description

| Doc | Board revision | Status | Date |
| --- | --- | --- | --- |
| DES-CTL | schematic rev 0.6 (`kicad/control/control.kicad_sch`, A2; netlist `kicad/control/control.net`) | Schematic ERC clean; panel parts placed, layout next | 18 Dec 2026 |

How the control brick meets its requirements (CTL-, AUD-, PWR- in [requirements](../requirements.md)). Interfaces:
[ICD-1](../interfaces/ICD-1-brick-connector.md) (bus), [ICD-2](../interfaces/ICD-2-brick-mechanics.md) (positions),
[ICD-3](../interfaces/ICD-3-dsp-brick-i2c.md) (DSP bricks), [ICD-4](../interfaces/ICD-4-mixer.md) (mixer). The
schematic is the master for designators and values; this file explains them. Rationale:
[ADR-008](../decisions/ADR-008-control-brick-rp2350b.md), [ADR-014](../decisions/ADR-014-display-module.md),
[ADR-010](../decisions/ADR-010-control-brick-jacks.md), [ADR-015](../decisions/ADR-015-control-panel-knobs.md).

## 1. Function

The left end of every stack and the only brick connected to the mixer and to power.

1. **Audio hub:** FX IN (mixer send) -> CHAIN to the bricks; RET from the end cap -> master effect -> FX OUT (mixer
   return). RET input 18 k, FX OUT 470 ohm: the mixer sees the same as from an effect brick.
2. **Power:** 12 V DC jack -> diode -> VIN for the whole stack; its own +5V, +3V3, +1V1.
3. **Tempo:** detects the BPM from FX IN, tap tempo, nudge (TAP held + encoder); sends the tempo to the bricks.
4. **Bus master:** brick count and end cap (LADDER), DIV buttons (BTN), SEL lines, SYNC_OFF, CLK_COUNT, I2C,
   DSP-brick address assignment.
5. **Master effect** between RET and FX OUT: echo-out, filter, beat repeat, reverb, tempo-synced; out = in - wet.
6. **User interface:** display, three knobs for the master effect, encoder, TAP / SYNC / AUTO, four LEDs.

Standalone it is a BPM meter / tap tempo with audio passing through: plug the end cap straight into it. No extra
parts (no standalone-only parts on this board).

### Panel and edges

| Kind | Items |
| --- | --- |
| Top face | knobs LEVEL, FEEDBACK / DECAY, TONE; 2.0 in IPS display, encoder (push), TAP, SYNC, AUTO, LEDs BEAT, SYNC, AUTO, POWER |
| Rear | FX IN L / R, FX OUT L / R (four RCA jacks, under the PCB); SWD header J7 behind a slot |
| Left wall | DC 12 V jack (under the PCB) |
| Right wall | brick connector J2 (socket) and the 2 peg holes |

### Behaviour

| Control or condition | Behaviour |
| --- | --- |
| TAP | sets the tempo; always overrides the detected tempo |
| AUTO | tempo detection on / off |
| SYNC | toggles SYNC_OFF for every brick together (synced or free-running) |
| Knobs | master effect LEVEL, FEEDBACK / DECAY, TONE (CTL-014) |
| Encoder | turn: master effect beat division; click: master effect on / off; hold: menu (effect, variant, DSP bricks), where turn moves and click confirms; with TAP held: tempo nudge (CTL-008) |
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
| 43 / 44 / 45 (ADC3-5) | knobs LEVEL, FEEDBACK / DECAY, TONE (KNOB_LEVEL / KNOB_FB / KNOB_TONE) |
| 1, 23, 34, 35, 38, 39, 46, 47 | free |

## 3. Display

- Module HS20S010B (LCSC C5329586): 2.0 in IPS, 240 x 320, ST7789V2, 4-wire SPI, 3.3 V, visible 40.86 x 30.6 mm,
  on its own PCB 63.2 x 36.2 mm, 2.5 mm thick at most, four corner holes 57.2 x 30.2 mm apart
  (`docs/reference/HS20S010B_C5329586.pdf`). Fitted by hand.
- J8: 1 x 10 pin header at 2.54 mm, footprint `Connector_PinHeader_2.54mm:PinHeader_1x10_P2.54mm_Vertical`. The
  module is soldered on with a long-pin header (the plastic on this PCB, at least 7 mm of pin above the plastic; a
  standard header's 6 mm only reaches 0.3 mm through the module), pins trimmed. Module pin n = J8 pin n:

| J8 | Module | Net |
| --- | --- | --- |
| 1 | GND | GND |
| 2 | VCC | +3V3 |
| 3 | SCL | DISP_SCK (GPIO14) |
| 4 | SDA | DISP_MOSI (GPIO15) |
| 5 | RES | DISP_RST (GPIO12) |
| 6 | DC | DISP_DC (GPIO16) |
| 7 | CS | DISP_CS (GPIO17) |
| 8 | BLK | DISP_BL (GPIO24, PWM) |
| 9 / 10 | FSO / FCS (font IC, not fitted) | open |

- Mounting: H4-H7, four M2.5 x 7 mm female-female standoffs, so the module is held with or without a case; glass
  top at the panel underside. Positions in [ICD-2](../interfaces/ICD-2-brick-mechanics.md#5-control-brick-pcb-95-x-95),
  fit and heights in [analyses 7](../verification/analyses.md#7-display-module-fit-and-height).
- The image orientation is a MADCTL setting: the module may also sit rotated 180 degrees if the layout prefers.
- Backlight: on the module, 4 white LEDs in parallel (3.0 V, 80 mA typical) from VCC through 10 ohm and an S8050;
  BLK drives its base through 1 k and has a 10 k pull-up, so the backlight is on when BLK floats (boot) and follows
  the PWM from GPIO24 after. From +3V3 the LEDs get about 30 mA: dimmer than their rating (OI-30).

## 4. Controls

Every panel part is through hole on the top side and hand-soldered ([ADR-015](../decisions/ADR-015-control-panel-knobs.md)).

- Knobs RV1 LEVEL, RV2 FEEDBACK / DECAY, RV3 TONE: CTR R09022N0-FB20B7.0-B503-000, 50 k linear (C18213417), as on
  the effect bricks; footprint `fx-parts:Potentiometer_CTR_R0902_Vertical`. Pin 3 (fully clockwise) to +3V3 (the
  ADC reference), pin 1 to GND, wiper to GPIO43 / 44 / 45 (ADC3-5) with C72-C74 100 nF to GND. 50 k pots: 66 uA
  each; source impedance 12.5 k at most, the 100 nF holds the ADC's sampling charge.
- TAP SW1 (10 k pull-up, 1 k to the switch), SYNC SW2, AUTO SW3 (internal pull-ups): Korean Hroparts
  K2-1102DP-S3SW-04 (C136674), 6 x 6 x 13 mm, under printed caps; footprint
  `Button_Switch_THT:SW_PUSH_6mm_H13mm` (pin spacing to check against the datasheet, OI-34).
- Encoder SW4: Alps EC11E15244G1 (C370970), 30 detents / 15 pulses, push switch, 20 mm D shaft; A / B with 10 k
  pull-ups and 10 nF, push with 10 k. Footprint `Rotary_Encoder:RotaryEncoder_Alps_EC11E-Switch_Vertical_H20mm`.
  Labelled BEAT: beat division, on / off, menu.
- LEDs 3 mm on 4 mm spacers (`LED_THT:LED_D3.0mm`): D3 BEAT red EKINGLUX EL304RD (C2856645), D4 SYNC yellow KENTO
  3AY2UD09 (C2843889), D5 AUTO and D2 POWER green Kingbright L-934LGD (C598463); listings to confirm (OI-34).
  BEAT, SYNC, AUTO from GPIO25-27 through 330 ohm (about 4 mA); POWER on +5V.

## 5. Bus side

Per [ICD-1](../interfaces/ICD-1-brick-connector.md); this brick holds the bus's pull-ups.

- I2C on GPIO4 / 5 directly, 4.7 k to +5V.
- SEL1-SEL5 and SYNC_OFF: open drain, 4.7 k to +5V on the pin side, then 1 k to the connector.
- CLK_COUNT on GPIO13 (PWM 6B counts its edges), R13 2.2 k to +5V: up to about 1.4 MHz from a PT2399 brick, and
  the rising edge must cross the threshold within its 0.36 us high time with a full stack's capacitance (about
  70 pF would already be the limit with 10 k).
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
| +5V | L78M05 | bus pull-ups, +5V_REF, POWER LED, U2 |
| +3V3 | U2 AMS1117-3.3 | RP2350B, flash, codec digital, display module with its backlight (about 40 mA), MCP6002, LEDs (about 130 mA, estimated) |
| +3.3VA | +3V3 through 10 ohm | codec analog |
| +1V1 | RP2350B internal switching regulator, L1 | RP2350B core |

- Never above 12 V on the DC jack.
- D1 carries the whole stack: control brick about 0.18 A, about 0.1 A per DSP brick, so about 0.7 A with five DSP
  bricks: within its 1 A but about 0.3 W. SS34 (C8678, Basic, 3 A, same footprint) gives margin (OI-23).
- L78M05: about 110 mA on +5V, (11.6 V - 5 V) x 0.11 A = 0.73 W. Generous copper under its tab, or a buck (OI-21).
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

Placement in [ICD-2](../interfaces/ICD-2-brick-mechanics.md#5-control-brick-pcb-95-x-95). **Top side: the panel
only** (section 4, the display module, J2, J7), all through hole. **Bottom side: every SMD part** (JLCPCB Economic
PCBA, one side), 6 mm high at most, beside the RCA and DC jacks. Bottom-side blocks (x, y seen from the top, as in
ICD-2):

| Block | Zone (x, y) | Contents |
| --- | --- | --- |
| POWER | x 3-26, y 22-46, around the DC jack (body x 0-14, y 30.5-39.5, under the PCB; centre pin J1.1 at x 13.6, y 35) | SS14 next to J1.1, L78M05 with tab copper, AMS1117-3.3, input caps; a few mm clear around the jack pins for hand soldering |
| MCU | x 8-30, y 48-88, left-rear, beside J8 (x = 4.5) | RP2350B, its regulator laid out as the Pico 2, crystal, flash, optional PSRAM; clear of the standoff screw heads at H4 / H6 |
| AUDIO | x 30-80, y 48-85, ahead of the RCA jacks | ES8388, 2 x NE5532, MCP6002 and their R / C |
| Bus parts | x 60-88, y 22-46, left of the socket | SEL / SYNC_OFF 1 k and 4.7 k, I2C 4.7 k, CLK_COUNT 2.2 k, ladder R14 / R15, C7 / C8, R16 |
| Panel R / C | next to their part | encoder and TAP pull-ups and RC, LED resistors; C72-C74 at GPIO43-45 (MCU block) |

- Keep the bottom-side parts clear of the THT pins of the pots, switches, encoder, LEDs and J8, of the standoff screw
  heads (H4-H7, 6 mm diameter) and of the M3 holes' 7 mm keep-out.
- Analog on the rear and right, digital on the left. CHAIN / RET / FXOUT run on an inner or bottom layer with a GNDA
  guard from the jacks to the audio block and to socket pins 1-8 (y 10-19), along x about 82 (right of TAP's pins
  and of the encoder).
  NT1 and a GNDA area sit at the jacks.
- The pots' wipers (KNOB_*) run to GPIO43-45 away from the I2S and the display SPI; their 100 nF at the MCU end.
- **Copy the Pico 2 core-regulator layout exactly** (Raspberry Pi insists); L1 stays on the MCU side, as far from
  the codec as the board allows.
- The display module covers x 2.5-65.7, y 48.0-84.2 on 7 mm standoffs; the top side under it is empty except J8.

## 11. Firmware notes

- The firmware has its own design description: [control-firmware.md](control-firmware.md), code in
  `firmware/control-brick`. Prototype on an RP2350B board (a Pico 2 lacks GPIO30-47,
  [test plan](../verification/test-plan.md#1-prototyping-with-a-raspberry-pi-pico-2)).

## 12. Parts that need attention

Extended parts (3.07 USD loading fee each per order): RP2350B, ES8388, AOTA inductor; 4 with the PSRAM.
Hand-soldered (through hole): J2 brick socket, J3-J6 RCA, DC jack, J7, RV1-RV3 pots, SW1-SW3 switches, the encoder,
D2-D5 LEDs on spacers, the display module on J8 with its four standoffs. JLCPCB assembles every SMD part, all on the
bottom side.
Full rules and costs: [manufacturing](../manufacturing.md).
