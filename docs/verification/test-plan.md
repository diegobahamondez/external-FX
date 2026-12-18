# Test plan: prototypes, bring-up and integration

| Doc | Revision | Status | Date |
| --- | --- | --- | --- |
| VER-TP | 1.0 | Draft | 18 Dec 2026 |

How each requirement is checked on hardware. Record results under each step (date, value, pass / fail) or in a
`results/` file next to this one. Requirement IDs refer to [requirements](../requirements.md); OI- numbers to
[open items](../open-items.md).

## 1. Prototyping with a Raspberry Pi Pico 2

The control brick's firmware is prototyped on a Pico 2 (RP2350A, 26 GPIO) or an RP2350B board with 48 GPIO, with
the same Pico SDK.

| Step | Checks | Req / OI |
| --- | --- | --- |
| 1.1 | Flash `firmware/bench-pico2/bench_pico2.uf2`, read the serial report: master-effect cycles per sample on one core; compare with the emulation ([analyses 6](analyses.md#6-master-effect-on-one-rp2350-core)) | CTL-010, OI-18 |
| 1.2 | Map the encoder, buttons and ADC inputs to the Pico 2's free pins through one pin-map header (it lacks GPIO30-47; ADC on GPIO26-28) | - |
| 1.3 | Connect the 2.0 in display, an ES8388 board and the brick bus (5 V I2C, SEL, CLK_COUNT) as on the schematic. GPIO0-29 tolerate 5 V while the Pico is powered; its ADC pins do not | - |
| 1.4 | A breadboard adapter with the 2x13 socket connects the prototype to a brick (the brick's left edge is the header) | - |

## 2. Test print (before ordering boards)

| Step | Checks | Req / OI |
| --- | --- | --- |
| 2.1 | Two empty bricks (28 mm) with pegs (3 x 7.5 mm at z = 8, left wall), clip and the HCTL pair on scrap boards (header left, socket right): push together twenty times; the pegs centre the brick before the pins touch; alignment and contact | MECH-002, OI-2 |
| 2.2 | A panel with one pot: bushing fit (measure the CTR bushing diameter), knob grip on 8.5 mm of shaft | MECH-004, OI-3 |
| 2.3 | Encoder bushing height against the panel | OI-20 |
| 2.4 | Left-wall cover and the rear-wall openings of the standalone variant | MECH-006 |
| 2.5 | Control brick lid with a display module in hand: hole spacing and diameter, module on 7 mm standoffs puts the glass at the panel underside, window over the visible area, foam gasket | OI-30 |

## 3. Control brick bring-up

| Step | Checks | Req / OI |
| --- | --- | --- |
| 3.1 | Current-limited 12 V: no shorts; +12V, +5V, +3V3, +1V1 present; reverse polarity blocked | PWR-001, PWR-002 |
| 3.2 | Scope +3V3: AMS1117 stable with ceramic output caps (no ringing); add a small tantalum or series resistance if it rings | OI-24 |
| 3.3 | L78M05 temperature at the real +5V load; measure the load | OI-21 |
| 3.4 | GPIO current from the 5 V bus pull-ups during power-up (+5V before +3V3) | OI-22 |
| 3.5 | SWD connects; crystal starts reliably with 33 pF (tune `PICO_XOSC_STARTUP_DELAY_MULTIPLIER` if needed) | CTL-012, OI-22 |
| 3.6 | Display shows an image; backlight PWM | CTL-006 |
| 3.7 | Codec: register read-back, BCLK / LRCK on a scope, audio RET -> FX OUT | CTL-010 |
| 3.8 | Dry with the codec unpowered / firmware halted: 0 dB, not inverted, 20 Hz-20 kHz | AUD-007 |
| 3.9 | Ladder: readings with 0-5 bricks (or resistor stand-ins), no end cap, each DIV button; debounce | BUS-005, CTL-007, OI-6 |
| 3.10 | BPM detection on music at 0 dBu, 80-180 BPM; behaviour with nothing at the send | CTL-004, CTL-005 |
| 3.11 | Master effect load on the real board; no audio dropouts | CTL-010 |

## 4. DSP brick bring-up

The steps of `firmware/dsp-brick/README.md` ("To do on the first board"): codec read-back and clocks, wet polarity
and level, core 1 load (about 55 % for the hall), saving a setting with audio running, ADC -> DAC latency (OI-15),
address assignment with the control brick. Plus:

| Step | Checks | Req / OI |
| --- | --- | --- |
| 4.1 | Power and +3V3 stability as 3.1 / 3.2 | OI-24 |
| 4.2 | Standalone build: runs from its knobs with no I2C master; LED blink code | DSP-002 |
| 4.3 | Dry 0 dB, not inverted; L-R crosstalk | AUD-003, DSP-006 |

## 5. Stack and mixer

| Step | Checks | Req / OI |
| --- | --- | --- |
| 5.1 | Control brick + end cap: audio passes FX IN -> FX OUT unchanged | SYS-009 |
| 5.2 | Address assignment with 1-5 DSP bricks in any order; two DSP bricks in one stack | BUS-004, OI-15 |
| 5.3 | SYNC on / off reaches every brick; divisions follow the tempo | CTL-003 |
| 5.4 | **Loop-gain tone test:** 1 kHz and 40 Hz sine at 0 dBu into FX IN, no effect running, 0 / 1 / 5 bricks: FX OUT level and polarity | AUD-005, OI-25 |
| 5.5 | **Mixer test (Xone:43):** a tone on one channel, X:FX Dry / Wet at Dry, centre, Wet: the main-mix level must not change (split law); does the return follow the channel fader and crossfader; the send carries no return (no feedback); measure the return input impedance | AUD-005, OI-26 |
| 5.6 | Meters at +6 / +10: no clipping in the stack at +6 | AUD-004 |
| 5.7 | No end cap: FX OUT silent, "no end cap" shown | CTL-007 |
