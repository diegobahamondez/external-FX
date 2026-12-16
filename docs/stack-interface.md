# Interface contract: the brick system

How the external-FX modules connect: mechanics, connector, audio, power, controls. This file is the contract between
the boards: change it first, then the boards.

**Decided 16 Dec 2026:** the effects are **bricks** placed side by side, each with its own knobs on top, plugged into
each other through their side walls (plan B of `docs\enclosure-plan.md`, pictures `docs\enclosure-3-plans.png` and
`docs\enclosure-3-plans-wiring.png`). This replaces the UNO shield stack. The echo boards ordered on 11 Dec 2026 keep
the old stack: see the appendix. **Decided** = agreed, with its date. **Open** = still to settle (section 11).

## 1. The brick system

- From left to right: **control brick**, any number of **effect bricks** in any order, **end cap**.
- Effect brick body: **64 W x 100 D x 28 H mm**, PCB **59 x 95 mm**. Control brick body 100 x 100 x 28 mm, PCB
  95 x 95 mm. End cap body 18 x 100 x 28 mm, PCB 13 x 40 mm. Every PCB inside 100 x 100 mm (JLCPCB's flat price).
  The exact geometry is in section 1a.
- Knobs and buttons on the top face, like the mixer's. No cables between bricks and no jack on an effect brick: the
  mixer's X:FX send and return plug into the control brick only.
- Each brick has the brick connector (section 2) on its side walls: a 2x13 right-angle **socket on the right**,
  a 2x13 right-angle **pin header on the left**, at the same height and depth on every brick (section 1a). The control
  brick has only the right one (socket), the end cap only the left one (header).
  **Changed 16 Dec 2026** (was header right / socket left, see `docs\connector-research.md`): power flows from the
  control brick to the right, so the open end of a stack is always a touch-safe socket and a header's pins are only
  live once they are inside the next socket.
- Bricks align on two printed pegs that **engage before the pins touch** and lock with a clip under the base. To prove
  on the test print (open item 2).
- **No hot-plugging**: switch the stack off (pull the DC jack) before adding or removing a brick.
- The order of the effects is the order of the bricks. Adding an effect: unclip the end cap, push the brick on,
  clip the end cap back.
- Printed in PETG. Every brick fits any printer.

## 1a. Brick geometry (standard v0.1, 16 Dec 2026)

**Decided 16 Dec 2026.** Drawing: `docs\brick-standard.png`. Derived from the CTR R0902 pot drawing
(`docs\reference\CTR_R0902_C18213417.pdf`) and the HCTL connector pair (`docs\reference\HCTL_PZ254-2-13-W-8.5_C2894993.pdf`,
`docs\reference\HCTL_PM254-2-13-W-8.5_C2897433.pdf`). **PCB coordinates**: mm, origin at the PCB's front-left corner,
x to the right, y towards the rear (in KiCad, draw the front edge at the bottom). Heights z: from the bottom of the body.

### Heights (every brick)

| Level | z (mm) | Why |
| --- | --- | --- |
| floor top | 2.0 | 2 mm printed floor |
| PCB bottom | 14.9 | 12.9 mm free below: the control brick's Nano and DC jack |
| PCB top | 16.5 | same in every brick, so the side connectors line up |
| brick connector pins | 17.77 / 20.31 | HCTL rows 1.27 / 3.81 above the PCB |
| panel underside | 26.0 | 9.5 above the PCB |
| panel top | 28.0 | 2 mm panel; the pot's bushing (11.5 above the PCB) ends flush with it and centres the pot |
| pot shaft tip | 36.5 | 8.5 mm of shaft above the panel, 7 mm of it flatted: knobs with a bore of 8 mm or less |

- Parts on the PCB's top side: **8.5 mm high at most** (1 mm under the panel). Electrolytics 6.3 x 5.4 mm fit.
- Below the PCB: only through-hole leads (2 mm max), except on the control brick (Nano, DC jack, 12 mm max).
- Walls and floor 2.0 mm, PCB 0.5 mm from the walls.

### Effect brick (PCB 59 x 95)

| Item | Position (x, y) | Part |
| --- | --- | --- |
| Knob 1 / knob 2 (rear row) | (16, 73.5) / (43, 73.5) | CTR R0902 or Bourns PTV09A-4, pins towards the front (7 mm), pin 1 = CCW end |
| Knob 3 / knob 4 (front row) | (16, 45.5) / (43, 45.5) | same |
| DIV- / DIV+ | (16, 15.5) / (43, 15.5) | TS-1187A-B-A-B (C318884, Basic, SMD 5.1 x 5.1 mm) under a printed cap |
| LED | (29.5, 15.5) | 0805 SMD (Basic) under a clear printed light pipe |
| Mounting holes | (29.5, 5), (4, 91), (55, 91) | M3, 3.2 mm, keep 7 mm diameter clear; printed bosses with heat-set inserts |
| Brick connector, left | pin header C2894993, rows at x = 2.16 / 4.70, y = 3.47 + 2.54 n | body overhangs the PCB edge by 2.2 mm into the wall, pins stand 5.7 mm out of the wall. Footprint `fx-parts:BrickConn_HCTL_2x13_RA_Header_LeftEdge` |
| Brick connector, right | socket C2897433, rows at x = 59 - 7.96 / 59 - 10.50, same y | body overhangs by 2.2 mm into the wall. Footprint `fx-parts:BrickConn_HCTL_2x13_RA_Socket_RightEdge` |
| Alignment pegs | left wall (header side): 2 pegs, 3 mm diameter, standing **7.5 mm** out of the wall with a 1 mm chamfer; right wall: 2 holes 3.3 mm, 9 mm deep in a printed boss; rear half (y about 60 and 85), **z = 8** (under the PCB, clear of it and of the 2 mm leads) | printed. The pegs are 1.8 mm longer than the pins: they centre the brick before any pin touches (no offset-by-one mate) and protect the pins when a brick is set down. Keep x 52-59 under the PCB free at y 55-90 for the hole bosses (control brick: x 88-95) |

- Knob pitch 27 mm across, 28 mm between rows, 15 mm knobs. Unused knob positions stay empty (panel without a hole).
- The connector occupies y 2.0-35.4 on both edges. Keep the left 6 mm and the right 12 mm of the PCB clear of other
  parts along that span. Pin n of section 2: position ceil(n / 2) from the front, odd n = lower row, even n = upper
  row, on both the header and the socket; the odd (lower) row is the hole row nearer the board edge on both parts.
  Our own footprints carry this numbering.
- Connector faces sit 0.3 mm behind the outer wall surface: the walls touch first, the pins engage 5.4 mm.
- Free for the circuit: the rest of the PCB, 5600 mm2 minus the keep-outs.

### Control brick (PCB 95 x 95): zones, to refine within 5 mm on its layout

| Item | Position (x, y) |
| --- | --- |
| TAP (12 mm cap) / SYNC / AUTO | (18, 16) / (42, 16) / (60, 16) |
| LEDs BEAT / SYNC / AUTO / POWER | (18, 28) / (42, 25) / (60, 25) / (76, 25) |
| Display 0.56 in (about 50.4 x 19 mm) | centre (53, 66) |
| TEMPO pot | (85, 50) |
| Nano, under the PCB, USB at the rear wall | zone x 9-27, y 52-95 (no through-hole pins above it) |
| FX IN / FX OUT jacks (PJ-307) at the rear edge | x = 38 / 54 |
| DC jack, under the PCB at the rear edge | x = 72 |
| Mounting holes | (4, 91), (91, 91), (47.5, 5) |
| Brick connector (socket only) | right edge, as on the effect brick |

### End cap (PCB 13 x 40)

- The pin header as on the effect brick's left edge (with its 2 alignment pegs); CHAIN_L to RET_L, CHAIN_R to RET_R,
  LADDER to D GND.

## 1b. Every board works standalone (rule, 16 Dec 2026)

**Decided 16 Dec 2026:** every board we design must work on its own *or* as a brick, using the same PCB. The only
difference is which hand-soldered parts are fitted. The BPM features (tempo, DIV, SYNC) are optional; an effect
without them must still work with its own knobs.

| Build | Fit | Leave off |
| --- | --- | --- |
| Brick (in a stack) | brick connectors (header left, socket right) | standalone jacks and DC jack |
| Standalone | FX IN / FX OUT 3.5 mm jacks (PJ-307) and the DC jack | the brick connectors, or fit them and cover the left wall (see below) |

Rules for every effect board:

1. **Jacks on the CHAIN nets.** FX IN (tip CHAIN_L_IN, ring CHAIN_R_IN, sleeve A GND) and FX OUT (CHAIN_L_OUT /
   CHAIN_R_OUT) are wired in parallel with the brick connectors. Unfitted or unplugged, they load nothing.
2. **Own power input.** A DC jack (XKB DC-005, C381116, 12 V centre positive) feeds +12V through an SS14 Schottky
   (C2480, JLC-assembled on every board). With the control brick's own SS14 this is a diode-OR: a standalone-built
   brick that is also plugged into a stack cannot back-feed or short either supply.
3. **Safe defaults with no bus.** Every input from the bus (SEL, SYNC_OFF, CLK_COUNT, I2C) has a pull resistor or
   firmware default that gives normal, free-running operation when nothing is connected: tempo from the brick's own
   knob, no clock sync, no I2C master expected. Firmware waits for the control brick's I2C, never requires it.
4. **Placement (effect brick, PCB coordinates of 1a):** FX IN / FX OUT at the rear edge, x = 18 / 31 (13 mm pitch,
   12 mm wide jacks), between the rear M3 holes and behind the rear pots (y 81-95; check the pot body at layout). DC jack under the PCB at the rear edge, x = 44 (12.9 mm free
   below, clear of the peg bosses at x 52-59). Their footprints stay on every board; the parts are hand-soldered.
5. **Case:** a standalone brick uses a body variant with the 3 rear-wall openings (same parametric body, openings on) and a **printed left-wall cover** that clips onto the 2 pegs. The cover is required
   when the header is fitted: on a self-powered brick the header pins carry +12 V.
6. **DIV- / DIV+** have no tempo to divide in standalone; the brick may use them for its own function (e.g. the
   reverb's preset), read by its own MCU only when that MCU has a free pin. Not required.
7. **Default build = brick.** On every schematic the standalone-only parts sit together inside a dashed purple box
   titled **STANDALONE ONLY - leave empty for a brick**, are marked **DNP** (KiCad draws them crossed out, and the
   default BOM leaves them off) and carry the field `Build = standalone only`. Parts needed in both builds (the
   SS14) stay outside the DNP marking. On the PCB the same parts get a silkscreen outline labelled **STANDALONE**
   so the box is visible when soldering.

Per board:

- **Control brick:** already standalone as a BPM meter / tap tempo with audio passing through: plug the end cap
  straight into it (the end cap is part of the same order). No extra parts.
- **Reverb brick:** J4 FX IN, J5 FX OUT (PJ-307), J6 DC jack, D2 SS14 added to the schematic (16 Dec 2026). The
  RP2040 runs from its own knobs (LEVEL, TONE, DECAY) when no I2C master is present; SEL1 is unused anyway.
- **Future PT2399 bricks (echo, delay):** SEL1 = CLK_OFF needs a pull-down so the clock divider runs free and the
  delay pot sets the time, as on the echo v1 without the Arduino.

## 2. Brick connector (2x13, 2.54 mm)

| Pin | Signal | Pin | Signal |
| --- | --- | --- | --- |
| 1 | CHAIN_L (audio, left to right) | 2 | A GND |
| 3 | CHAIN_R | 4 | A GND |
| 5 | RET_L (audio, right to left, passed unchanged) | 6 | A GND |
| 7 | RET_R | 8 | A GND |
| 9 | D GND | 10 | D GND |
| 11 | VIN 12 V | 12 | VIN 12 V |
| 13 | D GND | 14 | +5V_REF (control brick, 50 mA max) |
| 15 | SDA | 16 | D GND |
| 17 | SCL | 18 | SYNC_OFF (common, was D4) |
| 19 | CLK_COUNT (open drain, shared, was D5) | 20 | BTN (DIV buttons, analog) |
| 21 | LADDER (position ladder) | 22 | SEL1 |
| 23 | SEL2 | 24 | SEL3 |
| 25 | SEL4 | 26 | SEL5 |

- **Audio**: CHAIN enters a brick on its left, goes through its effect and leaves on its right. RET runs straight
  through every brick, untouched. The end cap joins CHAIN to RET. Audio pins sit at one end, each beside an A GND pin,
  separated from the digital pins by two D GND pins.
- **SEL lines shift by one at every brick**: a brick uses SEL1 from its left as its own select line and passes
  SEL2..SEL5 out on its right as SEL1..SEL4 (its right SEL5 stays open). The first brick after the control brick
  always sees the Nano's SEL1, the second SEL2, and so on: positions without jumpers, up to 5. A PT2399 brick uses
  its SEL as CLK_OFF (HIGH = clock divider in reset, CLK_COUNT released), exactly as the echo v1's D6 / D7.
- **Stack size: 5 effect bricks at most** (checked 16 Dec 2026). The SEL lines are the only hard limit; the rest
  of the bus would take more:

  | Part of the bus | Limit |
  | --- | --- |
  | SEL1-SEL5 (pins 22-26, Nano D6 / D7 / D9 / D10 / D11) | **5 bricks**: a 6th brick receives no SEL line |
  | LADDER / BTN | about 10 bricks. With 4.7 k sense and 1 k + 1 k per brick: brick count 25 ADC counts apart at 8 bricks, adjacent buttons 49 counts |
  | CHAIN / RET audio | no practical limit: every brick buffers, 6 joints cost -0.0002 dB |
  | VIN (2 pins, about 3 A each) | not a limit: 5 bricks at 100-150 mA is under 1 A. The DC adapter sets the budget |
  | I2C | addresses are per brick **type**: two bricks of the same type (two reverbs) collide. Different types are fine |
  | Width | 100 + 5 x 64 + 18 = 438 mm with 5 bricks |

  To go beyond 5 later: a 2x15 connector (SEL6, SEL7 and two more Nano pins), or a small MCU in every brick with
  positions found on the ladder and addresses given over I2C (then no SEL lines; the PT2399 bricks would need an MCU
  for CLK_OFF). Neither is planned for v1.
- **DIV buttons by ladder**: LADDER runs from the control brick (+5V_REF through a sense resistor) through two equal
  resistors in every brick to D GND in the end cap. Each brick's DIV- button connects BTN to the ladder at its left
  end, DIV+ at its middle. The Nano reads BTN (A6): the voltage gives the brick and the button; it reads the
  sense node (A7) to know how many bricks there are. One button at a time. Two resistors per brick, no chip, any order.
  Proposed values: sense resistor 4.7 k, 1 k per ladder resistor, 1 %. Checked for 1-5 bricks: the brick count
  reads 51 ADC counts apart or more, adjacent buttons 70 counts or more; 1 % tolerance moves a node by under 0.1 V.
  No end cap: LADDER floats at 5 V and the audio return is open; the Nano sees it and shows it on the display.
- **I2C** at 100 kHz, 5 V pull-ups on the control brick only. Addresses by brick type: echo DAC 0x62, delay DAC 0x63,
  reverb 0x30, future bricks per section 8. A 3.3 V brick needs its own level shifter (as the reverb).
- **Power**: VIN on two pins, from the control brick's DC jack. Every brick makes its own 5 V / 3.3 V.
  A brick built standalone (section 1b) can also feed VIN from its own DC jack, through its own SS14 (diode-OR).
- **Connector choice and handling** (research 16 Dec 2026, `docs\connector-research.md`): line audio through the
  HCTL 2.54 mm pair is fine (about 20 mOhm per contact; crosstalk from CLK_COUNT, 12.7 mm and two GND pins away,
  about 0.5 mV against a 1.1 V line peak). The risks are mechanical, so: header on the LEFT edge and socket on the
  RIGHT (the open end of a stack is touch-safe), alignment pegs longer than the pins (section 1a), gold-plated
  contacts where offered, **no hot-plugging**. USB-C board-to-board and magnetic pogo connectors were considered
  and kept for a v2.
- **Grounds** (decided 16 Dec 2026, with the reverb schematic): every brick joins its A GND and D GND at one point
  of its own (a net tie at its converter or clock logic, as the echo v1's NT1), and so does the control brick.
  The row then has one ground, carried on separate pins: audio return on 2, 4, 6, 8, power and logic return on
  9, 10, 13, 16. Keeping them apart up to the control brick was not workable for a brick with a codec.

## 3. Knobs on each brick

- **Decided 16 Dec 2026: at most 4 pots, 2 DIV buttons (DIV- / DIV+) and 1 LED** per effect brick, at the positions
  of section 1a. 15 mm knobs.

- Planned knobs:

| Brick | Knob 1 | Knob 2 | Knob 3 | Knob 4 | DIV buttons |
| --- | --- | --- | --- | --- | --- |
| Echo | TIME | FEEDBACK | LEVEL | BASS | echo note division |
| Delay | TIME | FEEDBACK | LEVEL | BASS | delay note division |
| Reverb | LEVEL | TONE | DECAY | (free) | pre-delay division; both held = plate / hall |
| Distortion / bitcrusher (future) | DRIVE | TONE | CRUSH | LEVEL | to define |
| Phaser / flanger (future) | DEPTH | FEEDBACK | MIX | MODE | sweep division |

- An effect that would need more than 4 knobs gets a shift function on its DIV buttons, not a wider brick (a wider
  PCB leaves JLCPCB's flat price).

Echo and delay pots (values and wiring from the echo v1, still valid for echo / delay v2):

| Pot | Value | Wiring | Clockwise = |
| --- | --- | --- | --- |
| TIME | 50 k linear (B), 2-terminal variable resistor | TIME to the CCW end, TIME_RTN to the wiper, CW end open | longer delay |
| FEEDBACK | 50 k linear (B) | WET to the CW end, FB to the wiper, A GND to the CCW end | more repeats |
| LEVEL | 50 k linear (B) | WET to the CW end, LVL to the wiper, A GND to the CCW end | more echo (CCW = none) |
| BASS | 100 k log (A), 2-terminal | HPF_CTL to the wiper and CW end, A GND to the CCW end | fuller echo bass |

- Keep the values: the echo levels and filter corners were calculated with them.
- **TIME_RTN is not a ground.** The echo circuit switches it. Keep both TIME nets off every ground.
- The pots sit on the brick's own PCB: no controls connector, no cable. WET (audio) and TIME stay short and away
  from I2C, CLK_COUNT and the SEL lines.
- Bourns PTV09A footprint: `Potentiometer_Bourns_PTV09A-4_Single_Vertical_DatasheetPins` in `kicad\lib\fx-parts.pretty`
  (pin 1 = CCW end). KiCad's stock `Potentiometer_Bourns_PTV09A-1_Single_Vertical` has pins 1 and 3 mirrored: the knobs
  would turn backwards. CTR pot: see below.

### Panel pots for every brick

**Decided 16 Dec 2026**, for cost. Applies to every brick. The echo v1 boards keep the Bourns pots they were ordered with.

| Taper | Part | LCSC | Price (10+, Dec 2026) |
| --- | --- | --- | --- |
| Linear (B), every value | CTR R09022N0-FB20B7.0 series, 9 mm, shaft perpendicular to the PCB, 20 mm flatted shaft. 50 k = `-B503-000` | C18213417 (50 k) | 0.36 USD |
| Log (A) | Bourns PTV09A-4020F-A104 (100 k), 9 mm, shaft perpendicular to the PCB (Bourns calls the -4 "horizontal / rear mount"), 20 mm flatted shaft | to confirm | 1.61 USD |

- Design new circuits around 50 k linear wherever the value is free, so one part covers most knobs.
- No cheap log pot was found at LCSC: the Bourns stays for the log positions (echo / delay BASS).
- Stock was about 800 pieces of the CTR 50 k across two LCSC numbers: check before each order.
- Footprint for the CTR pot: to draw in `kicad\lib\fx-parts.pretty` from its datasheet, pin 1 = CCW end, and
  checked against the datasheet's shaft and bushing heights before the panel is drawn.
- Both parts have a 20 mm flatted shaft: knobs for a D shaft, the same for every pot.
- Naming trap: Bourns' "vertical / side mount" (PTV09A-2, -3) and Alps' "horizontal" (RK09K1110) are the
  right-angle pots, shaft parallel to the PCB. Not used on the bricks.
- 100 k linear instead of log for the BASS pots would save 2.5 USD per board but bunches the bass change at one end
  of the travel: only after a try on a prototype.

## 4. Audio

- Mixer X:FX send -> control brick **FX IN** -> CHAIN -> each effect -> end cap -> RET -> control brick **FX OUT** ->
  mixer X:FX return. 3.5 mm stereo jacks (PJ-307, LCSC C2939173), tip = left, ring = right, sleeve = A GND.
- Line level about 0 dBu, AC coupled. Every effect brick: input 10 k or more, output 470 ohm per channel, passes its
  input (dry) at unity gain, not inverted, in stereo, and adds its effect on top.
- With no effect brick (control brick + end cap only) the audio passes straight through.
- No audio on any pin but 1-8 of the brick connector.

## 5. Control brick

### Panel and edges

| Kind | Items |
| --- | --- |
| Top face | display (0.56 in, 4 digit, common anode, TM1637), TAP, SYNC, AUTO, TEMPO pot, LEDs BEAT, SYNC, AUTO, POWER |
| Rear | FX IN, FX OUT (3.5 mm), DC 12 V jack, the Nano's USB |
| Right wall | brick connector (socket) and the 2 peg holes |

- SYNC toggles SYNC_OFF for every brick together. AUTO switches tempo detection on / off. TAP always overrides the
  detected tempo. TEMPO: what its position means is for the firmware (as the echo v1's delay pot).
- The display shows the BPM, and a brick's division for a moment after one of its DIV buttons.

### Arduino Nano

**Decided 16 Dec 2026:** an Arduino Nano clone (ATmega328P, USB-C, CH340), hand-soldered on headers under the control
brick's PCB, USB at the rear wall. A few USD; cheaper and simpler at 3 boards than an ATmega328P assembled by JLCPCB
with its own USB chip (2 more Extended parts). Powered from VIN through its own regulator.

| Nano pin | Use |
| --- | --- |
| A0 | TEMPO pot |
| A3 | BPM detector: low-passed L + R around 2.5 V (section 5, BPM detection) |
| A4 / A5 | I2C (SDA / SCL) |
| A6 | BTN (DIV buttons of every brick) |
| A7 | LADDER sense (number of bricks) |
| D2 | TAP, direct (timing) |
| D4 | SYNC_OFF |
| D5 | CLK_COUNT (Timer1 T1, the only fast counter input) |
| D6, D7, D9, D10, D11 | SEL1-SEL5 |
| D8 / D12 | TM1637 CLK / DIO |
| A1, A2, D3, D13 | spare (D3 = reserved sync / MIDI clock in) |

| TM1637 | Use |
| --- | --- |
| GRID1-GRID4 | the 4 digits (common anodes) |
| GRID5 | LED anodes: BEAT on SEG1, SYNC on SEG2, AUTO on SEG3 |
| K1 x SG1, K1 x SG2 | SYNC, AUTO buttons |

- TM1637 keys: one at a time, read with its read command every few ms. Per the datasheet's application circuit
  (V2.6 p.8) a key joins SGn to K1 directly, no diode; CLK / DIO 10k pull-ups and 100 pF. The LEDs are multiplexed with the digits: resistors and brightness chosen together on the prototype.

### Power

- DC jack 12 V regulated -> SS14 reverse-polarity diode -> bulk capacitor -> VIN to the brick connector and the Nano.
  Never above 12 V.
- One L78M05 (C58069) for 5V_DIG: TM1637, display, LEDs, the BPM detector's op-amp, +5V_REF and the I2C pull-ups.
- A GND and D GND joined here, at one point (section 2).

### BPM detection (on the control brick)

- Listens to the music before any effect: a high-impedance tap on **FX IN** (the mixer's X:FX send), ahead of the
  chain. It adds nothing to the audio. The Xone:43 user guide indicates the return is not fed back into the send
  (to confirm by ear).
- Limitation: with the Xone's Dry/Wet fully dry nothing reaches the send (user guide). The Arduino then holds the
  last tempo and locks again within a few beats.
- **Circuit, changed 16 Dec 2026 (schematic):** no rectifier. MCP6002 (Preferred, no fee) on +5V / GNDA:
  stage 1 inverting sum of L and R through 1 uF + 100k each, feedback 47k || 22 nF; stage 2 unity Sallen-Key
  47k / 47k, 33 nF / 15 nF (Q 0.74); around VREF_BPM = 2.5 V; 1k / 100 nF into A3. Simulated (ngspice, values from
  the schematic, L and R in phase): -1 dB at 60 Hz, -3 dB at 120 Hz, -19.5 dB at 300 Hz, -51 dB at 1 kHz.
- **Firmware** samples A3 (about 1-2 kHz), rectifies and smooths it in software, adaptive threshold, averaging of
  beat intervals, no sensitivity pot. One op-amp package and no diodes instead of two packages.

### Control brick schematic (drawn 16 Dec 2026)

`kicad\control\control.kicad_sch` (71 parts, ERC clean, netlist `kicad\control\control.net`).

- Power: DC jack (XKB DC-005, C381116) -> SS14 -> +12V (2 x 10 uF) to the Nano's VIN, the brick connector and an
  L78M05 for +5V (TM1637, display, LEDs, MCP6002, pull-ups, +5V_REF through 10 ohm). POWER LED green, 1k.
- Nano pins as in the table above. SYNC_OFF and SEL1-SEL5 through 1k (they reach the connector). TAP on D2 with
  10k pull-up and 1k to the switch. TEMPO (CTR 50k B) through 1k / 100 nF to A0.
- Bus: I2C pull-ups 4.7k and CLK_COUNT pull-up 10k to +5V, on this brick only. Ladder top: 4.7k from +5V_REF to
  LADDER (A7, 100 nF); BTN on A6 with 1M to GND and 100 nF.
- TM1637 (C5337160): SEG1-SEG8 to the display's a-g, dp; GRID1-GRID4 to its digits; GRID5 to the BEAT (red), SYNC
  (yellow), AUTO (green) LEDs, cathodes through 330 ohm to SEG1-SEG3; SYNC and AUTO keys from SEG1 / SEG2 to K1.
  CLK / DIO 10k + 100 pF. Display FJ5461BH (ZHIHAO, C38183, 0.56 in, common anode, 8.0 mm tall).
- FX IN / FX OUT: PJ-307; CHAIN and RET pass straight to and from the brick connector. GND and GNDA joined at NT1,
  at the jacks.

## 6. Reverb brick

**Decided 16 Dec 2026:** microcontroller reverb, chosen on sound (simulated) and cost against the BTDR-2H, two PT2399s
and the Spin FV-1. Listening test: `kicad\reverb\simulation\reverb_listening_test.html`. The BTDR-2H is kept as a
prototyping spare (`docs\reference\BTDR-2_datasheet.pdf`).

**Schematic drawn 16 Dec 2026:** `kicad\reverb\reverb.kicad_sch` (114 parts with the standalone option, ERC clean,
netlist `kicad\reverb\reverb.net`).

- **Audio**, per channel, two NE5532 stages on 12 V around VBIAS (VIN / 2, R2 / R3 with 2 x 10 uF):
  stage 1 inverting buffer (22k / 22k), stage 2 inverting summer of the dry (22k) and the wet (22k), feedback 22k:
  out = in - wet, so the dry passes at unity and not inverted. Input 10 uF + 22k (|| 100k to GNDA = 18k),
  output 10 uF + 470 ohm with 100k to GNDA. Simulated (ngspice, ideal op-amps, values from the schematic): dry 0 dB,
  0 degrees from 50 Hz to 20 kHz, -0.04 dB and 7 degrees at 20 Hz; -0.4 dB into a 10 k load from the 470 ohm.
  Stages clip at about +10.8 dBu (NE5532 swing on 11.6 V, from its datasheet).
- **Codec feed**: stage 1 output -> 10k -> node -> 10k to VBIAS, node -> 1 uF -> ES8388 LIN1 / RIN1 (20 k input):
  x 0.40, so the codec's 1 V rms full scale is reached at +10 dBu. Wet: LOUT1 / ROUT1 -> 2.2 uF -> 22k into stage 2.
- **ES8388** (datasheet rev 5.0): USB mode, codec as I2S master, MCLK 12 MHz from the RP2040's GPOUT0 (its crystal),
  fs = 48 kHz = MCLK / 250, BCLK = MCLK. One LRCK for ADC and DAC. 33 ohm series resistors on MCLK, BCLK, LRCK,
  DSDIN, ASDOUT. I2C address 0x10 (CE low) on the RP2040's own I2C1 (GP2 / GP3, 2.2k pull-ups). DVDD / PVDD from
  +3V3, AVDD / HPVDD from +3.3VA (10 ohm + 10 uF). VREF, ADCVREF, VMID 10 uF each. LIN2 / RIN2 / LOUT2 / ROUT2 unused.
- **RP2040** (Raspberry Pi hardware design rules): 12 MHz crystal X322512MSB4SI (20 pF load: 33 pF caps, 1k on
  XOUT), W25Q128JVSIQ 16 MB flash (JLCPCB Basic: no loading fee; replaces the W25Q16), core 1.1 V from its own
  regulator, RUN 10k pull-up, USB not used, JP1 solder jumper = boot without flash (not needed with SWD).

| RP2040 pin | Use |
| --- | --- |
| GP0 | UART TX to the debug header |
| GP2 / GP3 | codec I2C (I2C1) |
| GP4 / GP5 | stack I2C slave 0x30 (I2C0), through Q1 / Q2 BSS138 to the 5 V bus, 10k pull-ups on the 3.3 V side |
| GP18 / GP19 / GP20 / GP22 | I2S BCLK, LRCK, DSDIN (to the codec), ASDOUT (from the codec): PIO |
| GP21 | GPOUT0: 12 MHz master clock to the codec |
| GP25 | LED (0805 red, 1k) |
| GP26 / GP27 / GP28 | ADC: LEVEL, TONE, DECAY (CTR 50k B, 100 nF at each input) |

- **Power**: VIN -> L78M05 -> AMS1117-3.3. Load about 80 mA at most: L78M05 about 0.5 W (copper under its tab),
  AMS1117 0.14 W. NE5532s on VIN.
- **Ground**: GNDA (audio, codec analog, op-amps, VBIAS) and GND (digital) joined at one point, NT1, under the codec.
- **Brick connector**: J1 header (left), J2 socket (right), every bus line passed through, SEL shifted, own SEL1 unused.
  DIV buttons SW1 / SW2 on the ladder (R10, R11 1k).
- **Standalone option** (section 1b, boxed "STANDALONE ONLY" on the sheet, J4-J6 marked DNP): J4 FX IN and J5 FX
  OUT (PJ-307, C2939173) on CHAIN_L/R_IN and CHAIN_L/R_OUT,
  sleeves on GNDA; J6 DC jack (C381116) -> D2 SS14 (C2480, assembled on every board) -> +12V. In standalone the
  RP2040 runs from its own knobs and does not wait for the stack's I2C master. Fit the left-wall cover when J1 is
  fitted on a standalone build (+12 V on its pins).
- **Debug**: J3 1x4 (GND, SWCLK, SWDIO, UART TX), flashed with a Raspberry Pi Pico as debug probe.
- **JLCPCB**: Economic PCBA, top side. Extended parts: RP2040, ES8388 (2 x 3.07 USD per order); BSS138 and
  0603 15 nF are Preferred (no fee). Hand-soldered: J1, J2, J3, the three pots; J4-J6 for a standalone build.
- **Open:** the layout on the 59 x 95 mm board (section 1a); the I2C messages; the firmware.

## 7. Echo and delay bricks (v2)

Redesign of the echo v1 to section 1-4; the delay brick is the same board with the delay's values. What changes:

- No jacks, no J1 (DC), no J2-J4, no stacking headers: audio on CHAIN, power from VIN, pots and DIV buttons on the
  brick itself.
- CLK_OFF from the brick's SEL1 (instead of D6 / D7). DAC address by type: echo 0x62, delay 0x63 (MCP4725A1).
- Grounds per section 2 (open item 1).
- PCB 59 x 95 mm (section 1a). The echo v1 fitted 4 pots, 2 jacks, 4 connectors and the stacking headers in
  99 x 54 mm (5330 mm2); the brick gives 5600 mm2, with the jacks, connectors and headers gone.

## 8. Future bricks

- Only two more effects are planned: **distortion / bitcrusher** and **phaser / flanger with a synced sweep**.
- Their control voltages come from their own MCP4725 DACs on I2C, never from PWM: MCP4725A0 (0x60 / 0x61) or
  MCP4725A2 (0x64 / 0x65). 0x62 / 0x63 stay with echo / delay, 0x30 with the reverb.
- 4 pots, 2 DIV buttons and an LED at most (section 3). The expansion board of the earlier plan is dropped.

## 9. Manufacturing and cost (JLCPCB)

**Decided 16 Dec 2026:** JLCPCB makes the PCBs and assembles only the SMD parts; everything else is hand-soldered.
The goal is the lowest total cost.

JLCPCB prices read on 16 Dec 2026 (jlcpcb.com/help/article/pcb-assembly-price, Oct 2026). Check again before ordering:

| Item | Economic PCBA | Standard PCBA |
| --- | --- | --- |
| Setup | 8.18 USD | 25.56 USD single side, 51.12 double |
| Stencil | 1.53 USD | 8.21 / 16.42 USD |
| Loading fee per unique part | Basic and Preferred Extended free, Extended 3.07 USD | 1.53 USD, every part |
| SMT joint | 0.0016 USD | 0.0016 USD |
| Through-hole soldering by JLCPCB | 3.58 USD per order + 0.0164 USD per joint | same |

Rules for every brick:

1. **Economic PCBA, top side only.** 5 PCBs of each design, 3 assembled (the minimum is 2), 2 shipped bare as spares.
2. **JLCPCB places the SMD parts only.** Every SMD part is Basic or Preferred Extended unless no such part can do the
   job. Each Extended part costs 3.07 USD per order: list it in the table below with its reason.
3. **Hand-soldered, through hole:** pots, tactile switches, LEDs, brick connectors, display, jacks, DC jack, the Nano,
   SWD header. Their footprints are not marked for the assembly BOM / CPL. Bought new (LCSC, shipped with the
   JLCPCB order where possible). The parts in `old\ordered_components.csv` stay as prototyping spares.
4. **PCB:** 2 layers, FR-4 1.6 mm, 1 oz, green, leaded HASL, no gold fingers, castellations or V-cut. Tracks / gaps
   0.2 mm or more, via drill 0.3 mm / 0.6 mm pad or bigger. Order number in a set location on the silkscreen (free).
5. **Board size 100 x 100 mm or less** for every brick. The end cap is a break-off part of the control brick's PCB if
   JLCPCB keeps the single-design price for it (open item 4).
6. Same production flow as the echo: Fabrication Toolkit fields and the echo's rotation / position corrections for
   parts it shares; check JLCPCB's placement preview every order.

Part choices that follow from these rules (status in the JLCPCB library read 16 Dec 2026, to confirm on each part page):

| Function | Basic choice | Extended alternative and why it would be worth 3.07 USD |
| --- | --- | --- |
| 5 V regulators | L78M05 TO-252 (C58069), Basic | |
| Reverse polarity | SS14 (C2480), Basic | |
| BPM detector op-amp (5 V) | MCP6002 (C7377), Preferred Extended (no fee): rail-to-rail in and out, 1.8-6 V, one package | |
| Display driver | | TM1637 (C5337160, TM1637(TA2007), in stock), Extended: no Basic equivalent. C19187 is the TM1638 |
| Display (hand-soldered) | FJ5461BH (C38183), 0.56 in, 4 digit, common anode | |
| Brick connector | HCTL PZ254-2-13-W-8.5 pin header (C2894993, left edge) and PM254-2-13-W-8.5 socket (C2897433, right edge), right angle, same series, hand-soldered, about 0.54 USD each. Prefer gold-plated contacts when offered | Socket second source: Hong Cheng HC-PM254-8.5H-2x13PW (C22373937), check its drawing against section 1a before use |
| SMD LEDs, R, C | 0603 / 0805 from the Basic list | |
| Reverb brick: dry / wet op-amps (12 V) | NE5532 (C7426), Basic | OPA1678 (C192421), Extended: no audible gain here |
| Reverb brick: 3.3 V | AMS1117-3.3 (C6186), Basic, after an L78M05 | |
| Reverb brick: I2C level shifter | BSS138 (C7420339), Preferred (no fee): lower threshold than the 2N7002 at a 3.3 V gate | |
| Reverb brick: crystal | 12 MHz X322512MSB4SI (C9002), Basic | |
| Reverb brick: flash | W25Q128JVSIQ (C97521), Basic, 16 MB | |
| Reverb brick: processor, codec | | RP2040 (C2040), ES8388 (C365736): Extended, no Basic equivalent |

Extended parts per order: control brick 1 (TM1637), reverb brick 2 (RP2040, ES8388), echo / delay brick as
the echo v1 (PT2399 and its divider / logic parts, to recount in v2).

The free-loading list used for this table (Basic + Preferred Extended, 1586 parts, 16 Dec 2026):
`docs\reference\jlc-basic-preferred_2026-12-16.csv`, from cdfer.github.io/jlcpcb-parts-database.

**Cost estimate, 16 Dec 2026** (5 PCBs of each brick, 3 assembled and completed; parts and JLCPCB fees, before
shipping and VAT; the case is filament only, about 50-70 g per brick, estimated):

| | Fixed per order | Parts per brick | 3 built |
| --- | --- | --- | --- |
| Control brick (with a Nano clone, about 4 USD) | 15 USD | 7.8 USD | about 38 USD |
| Reverb brick | 21 USD | 6.1 USD | about 39 USD |
| End cap (break-off, header and a resistor) | - | 0.3 USD | about 1 USD |
| Together | | | **about 78 USD** |

Plus a Raspberry Pi Pico as SWD programmer (about 5 USD, once), shipping (roughly 25-45 USD) and 21 % VAT. The UNO
stack plan of earlier that day came to about 100 USD for the same two functions.

A standalone build of an effect brick adds two PJ-307 jacks and a DC jack, about 0.5 USD; it can then leave off the
two brick connectors (about 1.1 USD). The SS14 is on every board (0.01 USD).

## 10. Prototyping with an Arduino Mega

The firmware is written for the Nano and also runs on a Mega (same 5 V AVR family, same Arduino core) through one
pin-map header. Differences to respect on the Mega 2560:

- I2C on pins 20 / 21 (not A4 / A5).
- Timer1's external clock input T1 is not wired on the Mega board: count CLK_COUNT with **Timer5 on pin 47 (T5)**.
- Any free pins for SEL1-SEL5, TAP, SYNC_OFF and the TM1637; A6 / A7 exist on the Mega (A0-A15).
- A breadboard adapter with the 2x13 socket connects the Mega to a brick (the brick's left edge is the header).

## 11. Open

1. (Closed 16 Dec 2026: one join per brick, section 2.)
2. Test print: two empty bricks (28 mm) with pegs (3 x 7.5 mm at z = 8, left wall), clip and the HCTL pair on scrap
   boards (header left, socket right); push together twenty times, check that the pegs centre the brick before the
   pins touch, alignment and contact. Also a panel with one pot: bushing fit, knob grip on 8.5 mm of shaft. Also the
   left-wall cover and the rear-wall openings of the standalone variant (section 1b).
3. The CTR pot's bushing diameter is not on its drawing: measure a sample for the panel hole.
4. End cap as a break-off part of the control brick's PCB: JLCPCB quote (single-design price or not).
5. (Closed 16 Dec 2026: FJ5461BH, C38183, KiCad footprint CA56-12EWA, same pinout.)
6. Ladder: the proposed values (section 2) to confirm on the prototype, with the BTN filter and debounce.
7. The Nano clone (USB-C, CH340): which one; it must fit 12 mm under the PCB with its USB at the rear wall.
8. Stock: the HCTL socket had 246 pieces at LCSC on 16 Dec 2026 (header 1458): buy them with the first order.
   Second source for the socket: Hong Cheng C22373937 (drawing not yet checked).
9. Footprints: CTR R0902, both HCTL brick connectors (header on the left edge, socket on the right edge, pin
   numbering of section 1a) and the PJ-307 jack are drawn in
   `kicad\lib\fx-parts.pretty` (16 Dec 2026), with the ES8388, TM1637 and PJ-307 symbols in `fx-parts.kicad_sym`.
   Still to draw: the brick board outlines with their keep-outs (with the first layout).
10. Layouts of the reverb and control bricks; firmware (Nano and RP2040) and their I2C messages.
11. Socket second source Hong Cheng HC-PM254-8.5H-2x13PW (C22373937): check its drawing (row positions, body
    overhang, contact height) against section 1a before buying it.
12. Reverb layout: FX IN / FX OUT at x = 18 / 31 behind the rear pots: check the clearance to the pot bodies (about
    2 mm on paper) and the DC jack under the PCB at x = 44 against the peg bosses.
13. Firmware standalone behaviour (section 1b): RP2040 runs from its knobs with no I2C master; the Nano shows
    "no end cap" when LADDER floats. Decide what DIV- / DIV+ do on a standalone reverb (preset?) or leave unused.
14. Later, if more than 5 effect bricks are wanted: 2x15 connector or one MCU per brick (section 2, stack size).

## Appendix: echo v1 as built (UNO stack, ordered 11 Dec 2026)

The echo boards ordered on 11 Dec 2026 use the UNO stack below. They stay usable on the bench and with an UNO,
but nothing new is designed to this. Kept for reference; written on 13 Dec 2026.

### A.1 The UNO stack

- Bottom to top: Arduino UNO R3, echo shield, (delay shield, later), reverb shield, control board.
  The audio order is set by the patch cables, not by the stack order.
- Echo board: 99.0 x 53.84 mm, a UNO shield extended about 15 mm to the right, all four UNO holes kept.
- Every Arduino pin runs through the whole stack on stacking headers (sockets on top of the echo board).
- Gap to the board above: 8.5 mm when that board also uses stacking headers. With plain 2.54 mm male
  headers the plastic body adds about 2.5 mm (standard parts assumed, not measured).
- Nothing taller than 6.5 mm fits under a board (capacitors 5.5 mm). Pots therefore sit on the control board
  only, on its top side. Every part of the reverb board stays under 6.5 mm (the BTDR-2H, 10-12 mm, would not).
- With a control board fitted, the echo board is built WITHOUT its own pots (RV1, RV2, RV4, RV5) and
  without J1 (DC jack). A pot is fitted on one board or the other, never both.
- J3 / J4 are fitted on the echo board and left unplugged when a control board is used (see 4).

### A.2 Arduino header pins

| Pin | On the echo board | On the control board |
| --- | --- | --- |
| VIN | +12V rail of the whole stack (about 11-11.6 V, never above 12 V) | power in |
| GND | D GND (digital / power return) | power return |
| 5V | not connected | the Arduino's own 5 V: delay pot only, small loads |
| 3V3, IOREF, RESET, AREF | not connected | pass through |
| A0 | DELAY_POT: DC control voltage 0-5 V (100 nF to D GND on the echo) | delay pot wiper, see 4 |
| A1, A2, A3 | not connected | A3: BPM envelope in. A1, A2: spare, on the expansion connector (see 7) |
| A4 / A5 | I2C, 4.7 k pull-ups to the echo's +5V. Address 0x62 = echo DAC, 0x63 reserved for the delay DAC | no I2C device on the control board: passed to the expansion connector |
| D0 / D1 | not connected | USB serial: leave alone |
| D2 | TAP: 10 k pull-up to the echo's +5V, active low | tap button, see 4 |
| D3 | SYNC_IN: 10 k pull-up, reserved (sync / MIDI clock in) | not used yet |
| D4 | SYNC_OFF, Arduino output, 10 k pull-up. HIGH = TIME pot sets the delay, LOW = Arduino sets it | do not use |
| D5 | delay clock count, open drain, shared by the effect boards | do not use |
| D6 | CLK_OFF of the echo board | do not use |
| D7 | reserved: CLK_OFF of the delay board | do not use |
| D8 ... D13 | not connected | D8 / D12: TM1637 (display, 6 buttons, 3 LEDs). D9: spare, on the expansion connector. D10, D11, D13: spare |

Arduino pins carry power and digital control only. Never audio, never the audio pots.

The reverb board uses VIN, GND and A4 / A5 only (I2C slave at 0x30 through a level shifter, section 6). Every other
pin passes through it on its stacking headers.

### A.3 Controls connector J2 (echo v1)

Echo side: `J2`, JST PH 2.0 mm, 10 pin, side entry, SMD `S10B-PH-SM4-TB`, on the right edge. Plug: `PHR-10`.

**Decided:** the control board has two of these, one for the echo and one for the delay board, with the same
pinout. The delay board will be designed to this table.

| Pin | Signal | Connects to |
| --- | --- | --- |
| 1 | WET (echo signal, audio) | CW end of FEEDBACK pot and CW end of ECHO LVL pot |
| 2 | FB wiper | FEEDBACK pot wiper |
| 3 | A GND | CCW end of FEEDBACK pot |
| 4 | TIME | TIME pot, CCW end |
| 5 | TIME_RTN | TIME pot wiper (CW end left open) |
| 6 | HPF_CTL | ECHO BASS pot, wiper + CW end tied together |
| 7 | A GND | ECHO BASS pot, CCW end |
| 8 | A GND | spare ground |
| 9 | A GND | CCW end of ECHO LVL pot |
| 10 | ECHO LVL wiper | ECHO LVL pot wiper |

| Pot | Value | Part on the echo BOM | Clockwise = |
| --- | --- | --- | --- |
| TIME | 50 k linear (B), used as a 2-terminal variable resistor | Bourns PTV09A-4020F-B503 | longer delay |
| FEEDBACK | 50 k linear (B) | PTV09A-4020F-B503 | more repeats |
| ECHO LVL | 50 k linear (B) | PTV09A-4020F-B503 | more echo (CCW = none) |
| ECHO BASS | 100 k log (A), 2-terminal to A GND | PTV09A-4015U-A104 | fuller echo bass |

Rules:

- Keep the values: the echo levels and filter corners were calculated with them.
- **TIME_RTN (pin 5) is not a ground.** The echo board switches it. Keep both TIME pins off every ground.
- A GND is that effect board's audio ground. It meets D GND at one point only, on the effect board. On the
  control board each connector and its four pots form an island that touches nothing else: not D GND, not
  the header GND pins, not the other island.
- Pin 1 carries audio and TIME sets the delay clock: short traces, away from I2C, D5 and the display lines.
- Pot footprint of the Bourns PTV09A: `Potentiometer_Bourns_PTV09A-4_Single_Vertical_DatasheetPins` in
  `kicad\lib\fx-parts.pretty` (pin 1 = CCW end). KiCad's stock `Potentiometer_Bourns_PTV09A-1_Single_Vertical` has
  pins 1 and 3 mirrored: the knobs would turn backwards. Other pots: see "Panel pots" below.
- **Open:** the cable. PHR-10 to PHR-10, pin 1 to pin 1. Choose the cable (straight or reversed crimp)
  before placing the control board's connectors, and number them to match.

### A.4 Tap button and delay pot (echo v1 with the planned UNO control board)

**Decided:** through the header pins, no cable. `J3` and `J4` are fitted on the echo board but left
unplugged when a control board is used. Changed on 13 Dec 2026 from "stay unfitted": the echo boards
were ordered with both connectors in the BOM and placement files of 11 Dec.

- Tap button: between D2 and GND, with 1 k in series on the control board. The 10 k pull-up is on the echo
  board; the firmware also enables the Arduino's internal pull-up so the button works without the echo.
- Delay pot: between the Arduino 5V pin and GND, wiper to A0 through 1 k on the control board.
- D3 (SYNC_IN) stays reserved.
- Never a pot in `J4` and the control board's delay pot at the same time: A0 would read a mix of the two.
- The delay board has no `J3` / `J4`.

For reference, the two connectors on the echo board (JST PH 2.0 mm, side entry, through hole):

| Pin | J3 tempo (4 pin) | J4 delay pot (3 pin) |
| --- | --- | --- |
| 1 | +5V (echo's own regulator) | +5V (echo's own regulator) |
| 2 | TAP -> 1 k -> D2 | wiper -> 1 k -> A0 |
| 3 | SYNC_IN -> 1 k -> D3 | D GND |
| 4 | D GND | |

### A.5 J4 delay pot: questions and answers (13 Dec 2026)

The same summary is a note on the echo schematic, above "JLCPCB ASSEMBLY CORRECTIONS".

**What is J4 for?** A 3-pin plug (JST PH, side entry) for an off-board pot that the Arduino reads. It is not
in the audio path. Pinout in section 4. On the echo board the wiper goes through R47 (1 k) to A0, with C38
(100 nF) from A0 to D GND.

**What does the pot do, and does it set the delay of both the echo and the delay board?**

- One pot, one A0 reading for the whole stack. It acts only in Arduino mode (SYNC_OFF low). Otherwise each
  board's own TIME pot sets its delay and this pot is ignored.
- D4 (SYNC_OFF) is common, so both boards follow the Arduino together. One board cannot stay on its TIME
  pot while the other is synced.
- Each board has its own DAC (0x62 echo, 0x63 delay), so the two delay times can differ.
- **Open:** what the pot position means (tempo, delay time or note division). The new firmware defines it.
  The code in `firmware` is outdated and is not a reference.

**Why is it on the echo board and not on the control board?** When the tempo sync was added to the echo
(commit of 11 Dec), off-board controls reached an effect board by JST cable, as the four pots do through
`J2`. On 13 Dec the tap button and the delay pot were moved to the header pins (section 4). `J3` and `J4`
still let an echo and an Uno run synced with a wired pot and button, without a control board.

**The echo boards were ordered with J3 and J4 fitted. Is that a problem?** No. Unplugged, they are open
connectors. With a control board, leave both unplugged.
