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
  95 x 95 mm. End cap body 18 x 100 x 28 mm, PCB 13 x 40 mm (its own bare board, through hole only, section 1a).
  Every PCB inside 100 x 100 mm (JLCPCB's flat price).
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
| PCB bottom | 14.9 | 12.9 mm free below: the control brick's RCA and DC jacks |
| PCB top | 16.5 | same in every brick, so the side connectors line up |
| brick connector pins | 17.77 / 20.31 | HCTL rows 1.27 / 3.81 above the PCB |
| panel underside | 26.0 | 9.5 above the PCB |
| panel top | 28.0 | 2 mm panel; the pot's bushing (11.5 above the PCB) ends flush with it and centres the pot |
| pot shaft tip | 36.5 | 8.5 mm of shaft above the panel, 7 mm of it flatted: knobs with a bore of 8 mm or less |

- Parts on the PCB's top side: **8.5 mm high at most** (1 mm under the panel). Electrolytics 6.3 x 5.4 mm fit.
- Below the PCB: only through-hole leads (2 mm max), except on the control brick (DC jack, the four RCA jacks,
  12 mm max; the RCA jacks are 12.0 mm tall, 0.9 mm above the floor).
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

**Placement concept agreed 17 Dec 2026, revised for the RP2350B the same day:** `docs\control-brick-layout-concept.png`
(drawn by `docs\tools\draw_control_brick_concept.py`, top side and bottom side). One job per wall: **rear** = the
four RCA jacks and the SWD header J7 behind a slot, **left** = the DC jack (the control brick is always the left end
of a stack and has no brick connector there), **right** = the brick socket.

| Item | Position (x, y) |
| --- | --- |
| TAP (12 mm cap) / SYNC / AUTO | (18, 16) / (42, 16) / (60, 16) |
| LEDs BEAT / SYNC / AUTO / POWER | (18, 28) / (42, 25) / (60, 25) / (76, 25) |
| Display 2.0 in IPS (51.8 x 36.2 x 2.05 mm), in a lid pocket | centre (50, 66): x 24-76, y 48-84; window about 42.8 x 32.6 |
| Display ZIF J8 (moved 17 Dec 2026: the tail leaves the panel's left **short** edge) | about (7-10, 66) in the MCU zone, mouth towards the panel (+x), pin 1 to the rear; mouth 11-16 mm left of the glass edge |
| Encoder (EC11E, push), replaces the TEMPO pot | (86, 46) |
| FX IN L / FX IN R / FX OUT L / FX OUT R: four RCA jacks (RCJ-01x), under the PCB, rear wall | x = 35 / 49 / 64 / 78, leg row at y = 92.5 (2.5 mm inside the edge), bodies y 85.5-92.5, barrels 5 mm past the PCB edge |
| SWD header J7 (right angle), rear wall behind a slot | about x 16, y 92 |
| DC jack (DC-005, about 9 x 11 x 14 mm, to confirm), under the PCB, **left wall** | centre y = 30 (body x 0-14, y 25.5-34.5) |
| Mounting holes | (4, 91), (91, 91), (47.5, 5) |
| Brick connector (socket only) | right edge, as on the effect brick |

Top-side blocks (concept): POWER (SS14, L78M05 with tab copper, AMS1117-3.3, input caps) front-left near the DC
jack, x 3-26, y 33-49; MCU (RP2350B, its regulator laid out as the Pico 2, crystal, flash, optional PSRAM) left-rear,
x 3-24, y 50-90, the former Nano zone; AUDIO (ES8388, 2 x NE5532, MCP6002 BPM detector and their R / C, all SMD
under 2 mm) under the display, x 26-76, y 50-84, next to the RCA jacks; bus parts (SEL /
SYNC_OFF 1k and 4.7k, I2C 4.7k, CLK_COUNT 10k, ladder R14 / R15, C7 / C8, R16) left of the socket, x 66-82, y 3-21.
The display's cradle stands on a few small printed posts between the audio parts.

Analog on the rear and right, digital on the left and front: CHAIN / RET / FXOUT run on the bottom layer with a GNDA
guard from the jacks to the audio block and to socket pins 1-8, along x about 80 (clear of the encoder pins). NT1
and a GNDA area sit at the jacks. The core regulator's inductor stays on the MCU side, as far from the codec as the
board allows. The rear wall gets a recess around each RCA barrel (about 2.5 mm stands out of the 2 mm wall otherwise,
too little for a plug's outer sleeve).

### End cap (PCB 13 x 40)

**Decided 18 Dec 2026:** the end cap is **its own design**, ordered as a **bare PCB** (no assembly) in the same
JLCPCB cart as the bricks, and **through hole only**: no SMD part, so no assembly fees. Not a break-off or V-cut
part of another board: V-cut forces Standard PCBA on the board it is cut from (setup 25.56 USD, stencil 8.21 USD,
1.53 USD for each of the control brick's 43 unique SMD parts: about 78 USD more than Economic), plus the panel's
board and engineering fee, the different-design fee and the V-cut surcharge for a piece narrower than 15 mm.

- **J1:** the brick connector pin header (HCTL PZ254-2-13-W-8.5, C2894993), right angle, hand-soldered, on the left
  edge as on an effect brick (footprint `fx-parts:BrickConn_HCTL_2x13_RA_Header_LeftEdge`), with the 2 alignment
  pegs on the body's left wall.
- **Three traces, no components:** pin 1 CHAIN_L to pin 5 RET_L, pin 3 CHAIN_R to pin 7 RET_R, pin 21 LADDER to
  D GND (pins 9, 10, 13, 16). No resistor: the control brick's 4.7k sense resistor limits the current to about
  0.7 mA, and with no effect brick LADDER reads 0 V (zero bricks). The other pins are soldered for strength only.
- Mounting in the 18 mm body: to settle on its layout. The strip x 6-13 beside the connector keep-out is free;
  proposal: two M2.5 holes at about (9.5, 10) and (9.5, 28), or printed posts and a clip. Silkscreen "END CAP",
  the revision and the order-number location.
- The 13 mm side is under 3 cm: JLCPCB adds its small-board charge (amount not published; read it in the
  calculator) and about 0.05 USD per board for deburring.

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
6. **DIV- / DIV+** have no tempo to divide in standalone; the brick may use them for its own function, read by its
   own MCU only when that MCU has a free pin. Not required. The DSP brick does this: its RP2040 reads them directly
   (GP12 / GP13) for effect select (section 6a).
7. **Default build = brick.** On every schematic the standalone-only parts sit together inside a dashed purple box
   titled **STANDALONE ONLY - leave empty for a brick**, are marked **DNP** (KiCad draws them crossed out, and the
   default BOM leaves them off) and carry the field `Build = standalone only`. Parts needed in both builds (the
   SS14) stay outside the DNP marking. On the PCB the same parts get a silkscreen outline labelled **STANDALONE**
   so the box is visible when soldering.

Per board:

- **Control brick:** already standalone as a BPM meter / tap tempo with audio passing through: plug the end cap
  straight into it (the end cap is a separate bare board in the same order, section 1a). No extra parts.
- **Reverb brick:** J4 FX IN, J5 FX OUT (PJ-307), J6 DC jack, D2 SS14 added to the schematic (16 Dec 2026). The
  RP2040 runs from its own knobs (LEVEL, TONE, DECAY, KNOB 4) when no I2C master is present; its SEL1 input has a
  pull-down (R51), so it boots at its default address.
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
| 19 | CLK_COUNT (open drain, shared, was D5) | 20 | BTN (DIV buttons of the PT2399 bricks, analog; DSP bricks report theirs over I2C) |
| 21 | LADDER (position ladder) | 22 | SEL1 |
| 23 | SEL2 | 24 | SEL3 |
| 25 | SEL4 | 26 | SEL5 |

- **Audio**: CHAIN enters a brick on its left, goes through its effect and leaves on its right. RET runs straight
  through every brick, untouched. The end cap joins CHAIN to RET. Audio pins sit at one end, each beside an A GND pin,
  separated from the digital pins by two D GND pins.
- **SEL lines shift by one at every brick**: a brick uses SEL1 from its left as its own select line and passes
  SEL2..SEL5 out on its right as SEL1..SEL4 (its right SEL5 stays open). The first brick after the control brick
  always sees the control brick's SEL1, the second SEL2, and so on: positions without jumpers, up to 5. A PT2399 brick uses
  its SEL as CLK_OFF (HIGH = clock divider in reset, CLK_COUNT released), exactly as the echo v1's D6 / D7.
  A DSP brick (section 6a) reads its SEL1 on a GPIO for I2C address assignment, so two DSP bricks with different
  firmware can share a stack.
- **Stack size: 5 effect bricks at most** (checked 16 Dec 2026). The SEL lines are the only hard limit; the rest
  of the bus would take more:

  | Part of the bus | Limit |
  | --- | --- |
  | SEL1-SEL5 (pins 22-26, RP2350B GPIO6-10) | **5 bricks**: a 6th brick receives no SEL line |
  | LADDER / BTN | about 10 bricks. With 4.7 k sense and 1 k + 1 k per brick: brick count 25 ADC counts apart at 8 bricks, adjacent buttons 49 counts |
  | CHAIN / RET audio | no practical limit: every brick buffers, 6 joints cost -0.0002 dB |
  | VIN (2 pins, about 3 A each) | not a limit: 5 bricks at 100-150 mA is under 1 A. The DC adapter sets the budget |
  | I2C | addresses are per brick **type**: two bricks of the same type (two echoes) collide. Different types are fine. DSP bricks are the exception: they get their address by position through SEL1 (section 6a) |
  | Width | 100 + 5 x 64 + 18 = 438 mm with 5 bricks |

  To go beyond 5 later: a 2x15 connector (SEL6, SEL7 and two more MCU pins; the RP2350B has them free), or a small MCU in every brick with
  positions found on the ladder and addresses given over I2C (then no SEL lines; the PT2399 bricks would need an MCU
  for CLK_OFF). Neither is planned for v1.
- **DIV buttons by ladder**: LADDER runs from the control brick (its +5V through a sense resistor) through two equal
  resistors in every brick to D GND in the end cap. Each brick's DIV- button connects BTN to the ladder at its left
  end, DIV+ at its middle. The control brick reads BTN (GPIO41 / ADC1): the voltage gives the brick and the button; it reads
  the sense node (GPIO40 / ADC0) to know how many bricks there are. One button at a time. Two resistors per brick, no chip, any order.
  The DSP brick keeps its two ladder resistors (position count) but its buttons are not on BTN: its RP2040 reads
  them and reports them over I2C (changed 16 Dec 2026, section 6).
  Proposed values: sense resistor 4.7 k, 1 k per ladder resistor, 1 %. Checked for 1-5 bricks: the brick count
  reads 51 ADC counts apart or more, adjacent buttons 70 counts or more; 1 % tolerance moves a node by under 0.1 V.
  **Ratiometric (design review 16 Dec 2026; +3V3 since the RP2350B, 17 Dec 2026):** the sense resistor is fed from
  the ADC's reference rail (+3V3), not from +5V_REF behind its 10 ohm, so neither regulator tolerance nor a load on pin 14 moves
  the readings. With two separate 5 V regulators, a 4 % difference moved the 5-brick reading by 28 counts against a
  52-count gap to 4 bricks.
  BTN has 1M to D GND and 10 nF (10 ms): with 100 nF (100 ms) the released level slid through the lower buttons'
  windows (about 11 ms each) and could read as phantom presses.
  No end cap: LADDER floats at 3.3 V and the audio return is open; the control brick sees it and shows it on the display.
- **I2C** at 100 kHz, 5 V pull-ups on the control brick only. Addresses by brick type: echo DAC 0x62, delay DAC 0x63,
  DSP brick 0x30 by default, 0x30 + position after assignment (section 6a), future bricks per section 8. A 3.3 V brick needs its own level shifter (as the reverb).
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
| Reverb (DSP brick) | LEVEL | TONE | DECAY | KNOB 4 (set by the effect) | pre-delay division; short press of both = plate / hall; hold both 2 s = effect select (section 6a) |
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
  mixer X:FX return. **Control brick: four RCA jacks** (changed 16 Dec 2026): FX IN L / R, FX OUT L / R, Same Sky
  RCJ-013 (white, left) and RCJ-012 (red, right), centre = signal, shell = A GND. Standalone effect bricks keep the
  3.5 mm stereo jacks (PJ-307, LCSC C2939173): tip = left, ring = right, sleeve = A GND.
- Line level about 0 dBu, AC coupled. Every effect brick: input 10 k or more, output 470 ohm per channel, passes its
  input (dry) at unity gain, not inverted, in stereo, and adds its effect on top.
- With no effect brick (control brick + end cap only) the audio passes straight through.
- No audio on any pin but 1-8 of the brick connector.

## 5. Control brick

**Redesigned 17 Dec 2026:** an **RP2350B** replaces the Arduino Nano, a **2.0 in colour IPS display** replaces the
TM1637 and its 4-digit display, an **encoder with push** replaces the TEMPO pot, and the control brick gets its own
**master effect**: an ES8388 codec and the NE5532 dry / wet stage of the DSP brick, between RET and FX OUT. Schematic
`kicad\control\control.kicad_sch` (A2 sheet, 173 parts, ERC clean, netlist `kicad\control\control.net`).

### Panel and edges

| Kind | Items |
| --- | --- |
| Top face | 2.0 in IPS display, encoder (push), TAP, SYNC, AUTO, LEDs BEAT, SYNC, AUTO, POWER |
| Rear | FX IN L / R, FX OUT L / R (four RCA jacks, under the PCB); SWD header J7 behind a slot (firmware) |
| Left wall | DC 12 V jack (under the PCB) |
| Right wall | brick connector (socket) and the 2 peg holes |

- SYNC toggles SYNC_OFF for every brick together. AUTO switches tempo detection on / off. TAP always overrides the
  detected tempo. The encoder moves through menus and parameters (master effect, DSP bricks, divisions) and nudges
  the tempo; its push confirms.
- The display shows the BPM, the effects in the stack, a brick's division after one of its DIV buttons, the DSP
  bricks' effect names (section 6a) and the menus.
- **Master effect** at the end of the chain (RET -> effect -> FX OUT): echo-out, filter, beat repeat, reverb, all
  tempo-synced. out = in - wet: the dry passes at unity even if the firmware or the codec fails.
- No end cap: the loop is open and FX OUT is silent; the display says "no end cap" (no relay, decided 17 Dec 2026).

### RP2350B (U8)

- Raspberry Pi RP2350B, QFN-80, 48 GPIO (LCSC C42415655, Extended). 2 x Cortex-M33 at 150 MHz with single-cycle
  MAC, DSP instructions and FPU, 520 KB SRAM. Estimate: one core runs the master effect at the level of the whole
  two-core RP2040 DSP brick, the other the display, BPM, controls and bus. **Emulated 17 Dec 2026** (open item 18):
  the hall reverb, the heaviest effect, takes 41-55 % of one core at 150 MHz, the plate 19-27 %, the delays 5-7 %.
  To confirm on a Pico 2 with `firmware\bench-pico2` when one is at hand.
- **Firmware note:** `dsp/fx_engine.c` claims its core lock by reading a hardware spinlock register. On the RP2350
  the SDK uses software spinlocks by default (an RP2350 erratum), and that code then waits forever in
  `fx_engine_load()`. Port it to `spin_try_lock_unsafe()` / `spin_lock_unsafe_blocking()` / `spin_unlock_unsafe()`
  (same code on the RP2040). The Pico 2 benchmark builds with `PICO_USE_SW_SPIN_LOCKS=0` meanwhile.
- Circuit from Raspberry Pi's "Hardware design with RP2350" (`docs\reference\hardware-design-with-rp2350.pdf`,
  RP2350B minimal design): core regulator VREG_LX -> L1 3.3 uH Abracon AOTA-B201610S3R3-101-T (C42411119,
  Extended; polarity dot on the +1V1 side, footprint `fx-parts:L_Abracon_AOTA-B201610S` drawn from its datasheet)
  -> +1V1 = VREG_FB = DVDD; 4.7 uF 0402 on VREG_VIN and on +1V1; VREG_AVDD through 33 ohm + 4.7 uF; 100 nF on each
  supply pin, 10 uF bulk. **Copy the Pico 2 regulator layout exactly** (the guide insists) and keep it away from
  the codec.
- Crystal: X322512MSB4SI (JLCPCB Basic, 20 pF load) with 33 pF and 1k in XOUT, as on the reverb, instead of
  Raspberry Pi's ABM8-272-T3 with 15 pF: check the start-up on the prototype (Pico SDK
  `PICO_XOSC_STARTUP_DELAY_MULTIPLIER`).
- Flash W25Q128JVS 16 MB, BOOT solder jumper on QSPI_SS, SWD + UART TX on J7 (Raspberry Pi Pico as probe), all
  copied from the reverb. RUN 10k pull-up. USB pins unused.
- Optional PSRAM APS6404L-3SQR-SN 8 MB (C5333729) on the QSPI bus with GPIO0 = XIP_CS1n and a 10k pull-up:
  footprint only, **not fitted** (DNP); fit it for long loops / delays.
- **5 V inputs**: GPIO0-39 are fault tolerant (RP2350 datasheet: 5.5 V max while IOVDD = 3.3 V, 3.63 V while IOVDD
  is down). The ADC pins GPIO40-47 are not. So the 5 V bus (I2C, SEL, SYNC_OFF, CLK_COUNT) connects directly, and
  LADDER, BTN and BPM stay below 3.3 V. At power-up the bus pull-ups (+5V) rise a little before +3V3: the 4.7k / 10k
  pull-ups limit the current; check on the prototype.

| GPIO | Use |
| --- | --- |
| 0 | PSRAM chip select (XIP_CS1n, optional) |
| 2 / 3 | codec I2C (I2C1), 2.2k to +3V3 |
| 4 / 5 | brick bus I2C (I2C0) SDA5 / SCL5, 4.7k to +5V on this brick |
| 6-10 | SEL1-SEL5 (open drain) |
| 11 | SYNC_OFF (open drain) |
| 12 / 14 / 15 / 16 / 17 | display RST / SCK / MOSI / DC / CS (SPI1) |
| 13 | CLK_COUNT (PWM6 B input: edge counter) |
| 18-22 | I2S BCLK, LRCK, DSDIN, MCLK (GPOUT0, 12 MHz), ASDOUT, as on the reverb |
| 24 | display backlight PWM |
| 25 / 26 / 27 | LEDs BEAT / SYNC / AUTO |
| 28 / 29 / 30 | TAP / SYNC / AUTO buttons |
| 31 / 32 / 33 | encoder A / B / push |
| 36 | UART TX (debug, J7) |
| 37 | reserved: MIDI / sync in |
| 40 / 41 / 42 (ADC0-2) | LADDER, BTN, BPM_ENV |
| 1, 23, 34, 35, 38, 39, 43-47 | free |

### Display

- HS20HS072RX (LCSC C5329582): 2.0 in IPS, 240 x 320, ST7789, 4-wire SPI, 3.3 V logic, outline 51.8 x 36.2 x
  2.05 mm, visible 40.8 x 30.6 mm (`docs\reference\HS20HS072RX_C5329582.pdf`). Fitted by hand.
- **Considered (17 Dec 2026)**: the 0.56 in 7-segment display (too little for menus and effect names); HS's 128 x 64
  monochrome OLED modules at JLCPCB / LCSC with a 4-pin I2C header: 1.3 in SH1106 (C7465997, about 4.8 USD),
  1.54 in SSD1309 (C7465999, about 6.9 USD, 42.4 x 38 mm, `docs\reference\HS154L03W2C01_C7465999.pdf`) and
  2.42 in SSD1309 (C7466001 / C7466000, about 13 USD, little stock). Their SCL / SDA are rated 3.3 V max, so a
  5 V Nano needed level shifters and its 2 KB RAM limited the graphics. With the RP2350B (3.3 V, 520 KB) the 2.0 in
  colour IPS won: larger, cheaper (3.51 USD) and in stock (4263 on 17 Dec 2026). OLEDs also age with a static
  BPM shown for hours.
- J8: Hirose FH34SRJ-12S-0.5SH(50) (C424659, Extended), 12 pins at 0.5 mm, back flip, contacts top and bottom.
  Footprint `fx-parts:Hirose_FH34SRJ-12S-0.5SH_1x12-1MP_P0.50mm_Horizontal` drawn from the Hirose catalog
  (`docs\reference\Hirose_FH34SRJ.pdf`). Panel pin n = J8 pin n.
- **Tail and pin order** (worked out from the drawings, 17 Dec 2026, `docs\bench-and-tail\README.md`): the tail
  leaves a **short (36.2 mm) edge**, roughly centred, 20.7 mm past the outline, 12 contacts over 6.5 mm. Display face
  up, tail to the left: panel pin 1 is at the rear. Folding the tail never changes its order seen from above; only
  the connector's rotation does. With J8 to the left of the panel, mouth facing the panel, footprint pad 1 points to
  the rear and the order matches as drawn (no schematic change). A tail that loops back under the panel into a J8
  facing the other way would reverse the order (pin n = panel pin 13 - n). The contact face does not matter: the
  FH34SRJ contacts top and bottom. J8 sits at about (7-10, 66), mouth 11-16 mm left of the glass edge (about 7 mm
  drop, 3.5 mm of contacts inserted).
- Backlight: 4 white LEDs in parallel (3.0 V, 80 mA max): 47 ohm 0805 from +5V = about 42 mA, switched by Q1
  AO3400A (Basic) on the cathode side, PWM from GPIO24.
- Mounting: a pocket in the lid's underside (panel outline + 0.25 mm), a window about 42.8 x 32.6 mm with a 1 mm
  lip, the panel pressed against the lip by a 1 mm foam pad on a printed cradle (about 7 mm) on the PCB. The pocket
  has a slot on the left short edge for the tail; the cradle leaves the bend free. The tail drops about 7 mm to J8
  left of the panel. The ZIF takes 20-30 insertions.

### Controls

- TAP SW1 (10k pull-up, 1k to the switch), SYNC SW2, AUTO SW3 (internal pull-ups): TS-1187A as before.
- Encoder SW4: Alps EC11E15244G1 (C370970), 30 detents / 15 pulses, push switch, 20 mm D shaft; A / B with 10k
  pull-ups and 10 nF, push with 10k. Footprint `Rotary_Encoder:RotaryEncoder_Alps_EC11E-Switch_Vertical_H20mm`.
  Its bushing top is higher above the PCB than the CTR pot's 11.5 mm: check against the panel (open item).
- LEDs BEAT (red), SYNC (yellow), AUTO (green) from GPIO25-27 through 330 ohm (about 4 mA); POWER (green) on +5V.

### Bus side

- I2C on GPIO4 / 5 directly, 4.7k to +5V (pull-ups on this brick only, section 2).
- SEL1-SEL5 and SYNC_OFF: open drain (the firmware only pulls low or lets go, never drives high), 4.7k to +5V on the
  pin side, then the 1k to the connector. High is about 4.1 V into the reverb's 10k / 15k divider (2.4 V at its
  GP6). At boot the pins are inputs, so the lines are high until the firmware starts: harmless (a PT2399 brick's
  clock is held for a moment; a DSP brick only acts when addressed).
- CLK_COUNT on GPIO13 (PWM 6B counts its edges), 10k to +5V.
- Ladder top R15 4.7k from **+3V3** (the ADC reference) to LADDER -> GPIO40 / ADC0, 100 nF; BTN -> GPIO41 / ADC1,
  1M to GND, 10 nF. +5V_REF for the bricks through 10 ohm.

### Master effect (RET -> FX OUT)

- The DSP brick's audio and codec blocks, copied with their wiring (section 6, including the codec divider to GNDA):
  RET_L / RET_R -> 10 uF + 22k (|| 100k) -> NE5532 inverting buffer -> 10k / 10k -> 1 uF -> ES8388 LIN1 / RIN1;
  LOUT1 / ROUT1 -> 2.2 uF -> 10k into the summer -> 10 uF + 470 ohm -> FXOUT_L / FXOUT_R (RCA J4 / J6). VBIAS =
  12 V / 2. ES8388 in USB mode, I2S master, MCLK 12 MHz from GPIO21, address 0x10, +3.3VA through 10 ohm.
- The input impedance on RET is 18k and the output 470 ohm: the mixer's return sees the same as from an effect
  brick.
- Layout: the 33 ohm I2S series resistors go at the end that drives each line: at the codec for BCLK, LRCK and
  ASDOUT, at the RP2350B for MCLK and DSDIN (as on the reverb, section 6).

### Power

- DC jack 12 V regulated -> SS14 -> +12V (bricks, NE5532s, L78M05). Never above 12 V.
- The SS14 carries the whole stack: the control brick about 0.18 A (150 mA through the L78M05 plus the NE5532s)
  and about 0.1 A per DSP brick, so about 0.7 A with five DSP bricks. Within its 1 A, but about 0.3 W in an SMA
  package. **SS34** (C8678, Basic, 3 A, same SMA footprint) gives margin at no cost: decide before the order
  (open item 23).
- L78M05 -> +5V: bus pull-ups, +5V_REF, POWER LED, display backlight (42 mA) and U2 AMS1117-3.3 -> +3V3 (RP2350B,
  flash, codec digital, display logic, MCP6002, LEDs; about 100 mA, estimated). About 150 mA on +5V:
  (11.6 V - 5 V) x 0.15 A = 1.0 W in the L78M05: generous copper under its tab, or a buck converter (open item).
- The AMS1117-3.3 has only ceramic capacitors on its output (10 uF + 100 nF), as on the reverb brick. Its datasheet
  is written for tantalum (ESR for stability); ceramics usually work with this part but check for oscillation on
  the first boards (open item 24).
- GND and GNDA joined once, at NT1 at the jacks (section 2).

### BPM detection (on the control brick)

- Listens to the music before any effect: a high-impedance tap on **FX IN** (the mixer's X:FX send), ahead of the
  chain. It adds nothing to the audio. The Xone:43 user guide indicates the return is not fed back into the send
  (to confirm by ear).
- Limitation: with the Xone's Dry/Wet fully dry nothing reaches the send (user guide). The control brick then holds
  the last tempo and locks again within a few beats.
- **Circuit:** MCP6002 on **+3V3** / GNDA (changed 17 Dec 2026, for the 3.3 V ADC): stage 1 inverting sum of L and R
  through 1 uF + 100k each, feedback 47k || 22 nF; stage 2 unity Sallen-Key 47k / 47k, 33 nF / 15 nF (Q 0.74);
  around VREF_BPM = 1.65 V; 1k / 100 nF into GPIO42 / ADC2. Simulated at 5 V (filter response unchanged by the
  supply): -1 dB at 60 Hz, -3 dB at 120 Hz, -19.5 dB at 300 Hz, -51 dB at 1 kHz. The signal swing halves
  (about 0.5 V peak at 0 dBu in), well inside the rails.
- **Firmware** samples the ADC (about 1-2 kHz), rectifies and smooths it in software, adaptive threshold, averaging
  of beat intervals, no sensitivity pot.

### RCA jacks

- FX IN / FX OUT: four RCA jacks, J3 FX IN L (CHAIN_L), J5 FX IN R (CHAIN_R), J4 FX OUT L (FXOUT_L), J6 FX OUT R
  (FXOUT_R), fed by the master effect; shells on GNDA. CHAIN passes straight to the brick connector; RET goes through the master effect. GND and GNDA joined at NT1,
  at the jacks. Part: Same Sky (CUI) RCJ-013 white for L (LCSC C4992378), RCJ-012 red for R (C4991691), C-numbers
  as reported by an LCSC search on 16 Dec 2026, stock not confirmed: check the listings before ordering.
  Datasheet `docs\reference\SameSky_RCJ-01_datasheet.pdf` (rev 1.06). Symbol `fx-parts:RCA_Jack` (datasheet numbering:
  1 = shell, 2 = centre). Footprint `fx-parts:Jack_RCA_SameSky_RCJ-01_Horizontal`, holes from the datasheet's
  recommended layout: shell legs d2.6 at +-5.0 mm, centre d1.7, locating peg d2.6 4.5 mm behind (plated, on the shell
  pad). Body 11.0 W x 12.0 H x 14.5 D, jack centre 6.6 mm from the board: **too tall for the 9.5 mm above the PCB,
  so the jacks hang under it** (flip the footprint to the B side); jack centre at z = 8.3 mm.

## 6. Reverb brick

**Decided 16 Dec 2026:** microcontroller reverb, chosen on sound (simulated) and cost against the BTDR-2H, two PT2399s
and the Spin FV-1. Listening test: `kicad\reverb\simulation\reverb_listening_test.html`. The BTDR-2H is kept as a
prototyping spare (`docs\reference\BTDR-2_datasheet.pdf`).

**Schematic drawn 16 Dec 2026:** `kicad\reverb\reverb.kicad_sch` (118 parts with the standalone option and the DSP-brick additions of 6a, ERC clean,
netlist `kicad\reverb\reverb.net`).

- **Audio**, per channel, two NE5532 stages on 12 V around VBIAS (VIN / 2, R2 / R3 with 2 x 10 uF):
  stage 1 inverting buffer (22k / 22k), stage 2 inverting summer of the dry (22k) and the wet (22k), feedback 22k:
  out = in - wet, so the dry passes at unity and not inverted. Input 10 uF + 22k (|| 100k to GNDA = 18k),
  output 10 uF + 470 ohm with 100k to GNDA. Simulated (ngspice, ideal op-amps, values from the schematic): dry 0 dB,
  0 degrees from 50 Hz to 20 kHz, -0.04 dB and 7 degrees at 20 Hz; -0.4 dB into a 10 k load from the 470 ohm.
  Stages clip at about +10.8 dBu (NE5532 swing on 11.6 V, from its datasheet).
- **Codec feed**: stage 1 output -> 10k -> node -> 10k to GNDA, node -> 1 uF -> ES8388 LIN1 / RIN1 (20 k input):
  x 0.40, so the codec's 1 V rms full scale is reached at +10 dBu. Wet: LOUT1 / ROUT1 -> 2.2 uF -> 10k into stage 2
  (x 2.2, changed from 22k on 16 Dec 2026): DAC full scale (1 V rms) = +9.1 dBu at the output, so a wet equal to the
  dry is possible up to +9 dBu (chorus, flanger, delay mixes; with 22k it clipped above +2.2 dBu). Cost: DAC noise
  at the output -87 dBu instead of -94 dBu (ES8388 DAC SNR 96 dB, datasheet rev 5.0). Simulated (ngspice, ideal
  op-amp): dry still x 1.000, wet x 2.20, wet corner 7.9 Hz (-0.5 dB at 20 Hz).
  **The divider returns to GNDA, not VBIAS** (changed 16 Dec 2026, design review): to VBIAS it pushed signal
  current into the bias shared by both channels; simulated L-to-R crosstalk -29.5 dB at 20 Hz, -43 dB at 100 Hz,
  -63 dB at 1 kHz. To GNDA: no crosstalk in the simulation, codec feed still x 0.40 (x 0.38 at 20 Hz), the op-amp
  sees 20 k DC load more.
- **ES8388** (datasheet rev 5.0): USB mode, codec as I2S master, MCLK 12 MHz from the RP2040's GPOUT0 (its crystal),
  fs = 48 kHz = MCLK / 250. BCLK = MCLK / 5 = 2.4 MHz, set by the firmware (register 8; the automatic setting would give BCLK = MCLK = 12 MHz, too fast for a PIO slave). One LRCK for ADC and DAC. 33 ohm series resistors on MCLK, BCLK, LRCK,
  DSDIN, ASDOUT, each placed at the end that drives its line (layout): at the codec for BCLK, LRCK and ASDOUT (the codec
  is the I2S master), at the RP2040 for MCLK and DSDIN. I2C address 0x10 (CE low) on the RP2040's own I2C1 (GP2 / GP3, 2.2k pull-ups). DVDD / PVDD from
  +3V3, AVDD / HPVDD from +3.3VA (10 ohm + 10 uF). VREF, ADCVREF, VMID 10 uF each. LIN2 / RIN2 / LOUT2 / ROUT2 unused.
- **RP2040** (Raspberry Pi hardware design rules): 12 MHz crystal X322512MSB4SI (20 pF load: 33 pF caps, 1k on
  XOUT), W25Q128JVSIQ 16 MB flash (JLCPCB Basic: no loading fee; replaces the W25Q16), core 1.1 V from its own
  regulator, RUN 10k pull-up, USB not used, JP1 solder jumper = boot without flash (not needed with SWD).

| RP2040 pin | Use |
| --- | --- |
| GP0 | UART TX to the debug header |
| GP2 / GP3 | codec I2C (I2C1) |
| GP4 / GP5 | stack I2C slave, 0x30 by default (I2C0), through Q1 / Q2 BSS138 to the 5 V bus, 10k pull-ups on the 3.3 V side |
| GP6 | own SEL1 from J1.22 through R50 10k, R51 15k to GND (5 V -> 2.9 V, 3.15 V at 5.25 V): address assignment |
| GP18 / GP19 / GP20 / GP22 | I2S BCLK, LRCK, DSDIN (to the codec), ASDOUT (from the codec): PIO |
| GP21 | GPOUT0: 12 MHz master clock to the codec |
| GP25 | LED (0805 red, 1k) |
| GP26 / GP27 / GP28 / GP29 | ADC: LEVEL, TONE, DECAY, KNOB 4 (RV4, at (43, 45.5)) (CTR 50k B, 100 nF at each input) |
| GP12 / GP13 | DIV- / DIV+ buttons SW1 / SW2 to GND, internal pull-ups |
| GP1, GP7-GP11, GP14-GP17, GP23, GP24 | free; USB pins unused |

- **Power**: VIN -> L78M05 -> AMS1117-3.3. Load about 80 mA at most: L78M05 about 0.5 W (copper under its tab),
  AMS1117 0.14 W. NE5532s on VIN. The AMS1117 has only ceramic output capacitors: check its stability on the first
  boards (open item 24).
- **Ground**: GNDA (audio, codec analog, op-amps, VBIAS) and GND (digital) joined at one point, NT1, under the codec.
- **Brick connector**: J1 header (left), J2 socket (right), every bus line passed through, SEL shifted, own SEL1 to GP6.
  R10 / R11 1k on the ladder (position count). DIV buttons SW1 / SW2 are NOT on BTN (changed 16 Dec 2026): they go
  to GP12 / GP13 and GND; the RP2040 reads them itself (standalone too) and reports presses to the control brick over I2C.
- **Standalone option** (section 1b, boxed "STANDALONE ONLY" on the sheet, J4-J6 marked DNP): J4 FX IN and J5 FX
  OUT (PJ-307, C2939173) on CHAIN_L/R_IN and CHAIN_L/R_OUT,
  sleeves on GNDA; J6 DC jack (C381116) -> D2 SS14 (C2480, assembled on every board) -> +12V. In standalone the
  RP2040 runs from its own knobs and does not wait for the stack's I2C master. Fit the left-wall cover when J1 is
  fitted on a standalone build (+12 V on its pins).
- **Debug**: J3 1x4 (GND, SWCLK, SWDIO, UART TX), flashed with a Raspberry Pi Pico as debug probe.
- **JLCPCB**: Economic PCBA, top side. Extended parts: RP2040, ES8388 (2 x 3.07 USD per order); BSS138 and
  0603 15 nF are Preferred (no fee). Hand-soldered: J1, J2, J3, the four pots; J4-J6 for a
  standalone build.
- **Firmware started 16 Dec 2026:** `firmware/dsp-brick` (reverb plate / hall and a delay, tested on the PC against the listening-test engine; not yet run on a board). I2C messages proposed in `firmware/dsp-brick/PROTOCOL.md`.
- **Open:** the layout on the 59 x 95 mm board (section 1a); the first board bring-up (`firmware/dsp-brick/README.md`, to do).

## 6a. The reverb brick is a reprogrammable DSP brick

**Decided 16 Dec 2026:** the reverb PCB is a general DSP brick (RP2040 + ES8388, 4 knobs, 2 DIV buttons, 1 LED).
The effect is the firmware: reverb, delay / echo, chorus, flanger, shimmer, bitcrusher, ... The analog dry path
stays: out = in - wet, so the audio still passes if the firmware or the codec fails. Hence the effects that ADD a
wet signal fit best; effects that must REPLACE the dry (a true phaser, tremolo, wah) only approximate, because the
ADC -> DAC latency (to measure, probably under 1 ms) puts a fixed comb filter on wet + dry.

- **Headroom**: 2 x Cortex-M0+, no FPU (fixed point). The firmware runs them at 200 MHz (officially supported since Pico SDK 2.1.1, core at 1.15 V): about 4170 cycles per sample per core at 48 kHz (2770 at 133 MHz). The hall reverb needs about 2200.
  264 KB SRAM: about 0.7 s of stereo 16-bit delay after a reverb tank; the flash cannot hold delay lines.
- **Programming: SWD only** (decided 16 Dec 2026; USB-C and a microSD socket were drawn and dropped the same day:
  one firmware holds every effect, so nothing has to be reflashed to change the effect).
  - J3 with a Raspberry Pi Pico as probe. Place J3 at the rear edge behind a small slot in the case, so an update
    is: plug in the probe, flash, unplug, without opening the brick (layout).
  - JP1 stays as before; the RP2040's USB pins stay unused.
- **Effect choice** (16 Dec 2026): one firmware carries every effect (16 MB flash); nothing is reflashed to change
  the effect. The RP2040 reads DIV- / DIV+ itself (GP12 / GP13), in a stack and standalone. Proposed gesture: hold
  both 2 s = effect select, DIV- / DIV+ step, a pause confirms; the wet fades out and in, and the choice is kept
  in flash. A short press of both = plate / hall (reverb).
- **Which effect is on**: in a stack, the control brick's display shows a short name (`rEv`, `dLY`, `Cho`, `FLG`)
  while selecting and briefly after any DIV press (the RP2040 reports it over I2C). Standalone: blink code on the
  brick's LED (GP25): N blinks = effect N, after every change and at power-up; then the LED returns to its normal
  use. An RGB LED (WS2812C-2020, C55160508, Extended) was considered and not taken.
- **Address assignment**: every DSP brick boots at 0x30. At start the control brick raises one SEL line at a time; the DSP
  brick whose SEL1 (GP6) is high answers at 0x30 and takes the address the control brick gives it (0x30 + position), so
  several DSP bricks can share a stack. A PT2399 brick sees a short CLK_OFF pulse meanwhile: harmless. Protocol
  proposed 16 Dec 2026 with the firmware: `firmware/dsp-brick/PROTOCOL.md`.
- **Processor: RP2040 (decided 16 Dec 2026).** The RP2350A was considered (LCSC C42411118: 2 x Cortex-M33 at
  150 MHz with FPU and DSP instructions, 520 KB SRAM, PSRAM support) and not taken: it needs a new MCU block (QFN-60,
  internal switching core regulator with a 3.3 uH inductor and its layout rules near audio) and probably one more
  Extended part. The RP2040 is enough for the planned effects in fixed point, with the delay-length limit above.
- **Panel labels**: the knobs mean different things per effect; generic labels or a per-effect printed insert, to
  decide with the panel.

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
- Since the DSP brick (section 6a, 16 Dec 2026) both can also be firmware on that brick instead of new boards: a
  bitcrusher and a flanger fit its dry + wet design; a true phaser only approximates. Own boards or firmware: open.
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
3. **Hand-soldered, through hole:** pots, tactile switches, LEDs, brick connectors, display panel, encoder, jacks, DC jack,
   SWD header. Their footprints are not marked for the assembly BOM / CPL. Bought new (LCSC, shipped with the
   JLCPCB order where possible). The parts in `old\ordered_components.csv` stay as prototyping spares.
4. **PCB:** 2 layers, FR-4 1.6 mm, 1 oz, green, leaded HASL, no gold fingers, castellations or V-cut. Tracks / gaps
   0.2 mm or more, via drill 0.3 mm / 0.6 mm pad or bigger. Order number in a set location on the silkscreen (free).
5. **Board size 100 x 100 mm or less** for every brick. No panels, break-off parts or V-cuts: they lose the flat
   price and V-cut is not offered with Economic PCBA. The end cap is its own bare, through-hole board in the same
   cart (decided 18 Dec 2026, section 1a).
6. Same production flow as the echo: Fabrication Toolkit fields and the echo's rotation / position corrections for
   parts it shares; check JLCPCB's placement preview every order.

Part choices that follow from these rules (status in the JLCPCB library read 16 Dec 2026, to confirm on each part page):

| Function | Basic choice | Extended alternative and why it would be worth 3.07 USD |
| --- | --- | --- |
| 5 V regulators | L78M05 TO-252 (C58069), Basic | |
| Reverse polarity | SS14 (C2480), Basic; SS34 (C8678, Basic, 3 A, same SMA footprint) for the control brick, open item 23 | |
| BPM detector op-amp (3.3 V since 17 Dec 2026) | MCP6002 (C7377), Preferred Extended (no fee): rail-to-rail in and out, 1.8-6 V, one package | |
| Control brick: processor (17 Dec 2026) | | RP2350B (C42415655), Extended: 48 GPIO, M33 with DSP / FPU for the master effect |
| Control brick: RP2350 core inductor | | Abracon AOTA-B201610S3R3-101-T (C42411119), Extended: the part Raspberry Pi specifies (polarity marked) |
| Control brick: display connector | | Hirose FH34SRJ-12S-0.5SH(50) (C424659), Extended: 0.5 mm ZIF, top and bottom contacts |
| Control brick: display (hand-fitted) | HS20HS072RX (C5329582), 2.0 in IPS 240 x 320, ST7789 SPI, 3.51 USD | |
| Control brick: encoder (hand-soldered) | Alps EC11E15244G1 (C370970), push switch | |
| Control brick: codec, op-amps | as the reverb brick: ES8388 (Extended), NE5532 (Basic) | |
| Control brick: optional PSRAM | | APS6404L-3SQR-SN (C5333729), Extended: footprint only, not fitted by default |
| Brick connector | HCTL PZ254-2-13-W-8.5 pin header (C2894993, left edge) and PM254-2-13-W-8.5 socket (C2897433, right edge), right angle, same series, hand-soldered, about 0.54 USD each. Prefer gold-plated contacts when offered | Socket second source: Hong Cheng HC-PM254-8.5H-2x13PW (C22373937), check its drawing against section 1a before use |
| SMD LEDs, R, C | 0603 / 0805 from the Basic list | |
| Reverb brick: dry / wet op-amps (12 V) | NE5532 (C7426), Basic | OPA1678 (C192421), Extended: no audible gain here |
| Reverb brick: 3.3 V | AMS1117-3.3 (C6186), Basic, after an L78M05 | |
| Reverb brick: I2C level shifter | BSS138 (C7420339), Preferred (no fee): lower threshold than the 2N7002 at a 3.3 V gate | |
| Reverb brick: crystal | 12 MHz X322512MSB4SI (C9002), Basic | |
| Reverb brick: flash | W25Q128JVSIQ (C97521), Basic, 16 MB | |
| Reverb brick: processor, codec | | RP2040 (C2040), ES8388 (C365736): Extended, no Basic equivalent |

Extended parts per order: control brick 4 (RP2350B, ES8388, AOTA inductor, FH34SRJ; 5 with the PSRAM), reverb brick 2 (RP2040, ES8388), echo / delay brick as
the echo v1 (PT2399 and its divider / logic parts, to recount in v2).

The free-loading list used for this table (Basic + Preferred Extended, 1586 parts, 16 Dec 2026):
`docs\reference\jlc-basic-preferred_2026-12-16.csv`, from cdfer.github.io/jlcpcb-parts-database.

**Cost estimate, 16 Dec 2026** (5 PCBs of each brick, 3 assembled and completed; parts and JLCPCB fees, before
shipping and VAT; the case is filament only, about 50-70 g per brick, estimated):

| | Fixed per order | Parts per brick | 3 built |
| --- | --- | --- | --- |
| Control brick (RP2350B, ES8388 master effect, 2.0 in IPS, four RCA jacks; 17 Dec 2026, estimate before its BOM) | 24 USD | about 22 USD | about 90 USD |
| Reverb / DSP brick (from its BOM, 16 Dec 2026: 99 SMD parts, 317 joints; flash W25Q128 2.57 USD alone) | 18 USD | 11.5 USD (8.4 SMD parts, 0.5 joints, 2.5 hand-soldered) | about 52 USD |
| End cap (separate bare PCB, through hole: the header only; 18 Dec 2026) | about 2 USD for 5 PCBs + small-board charge | 0.54 USD | about 4 USD + small-board charge |
| Together | | | **about 146 USD** + the end cap's small-board charge |

The RCA change (16 Dec 2026) adds about 6 USD per control brick: four RCJ-01x at about 1.4-1.8 USD each (single-unit
LCSC prices as reported by a search, not read from the listings) instead of two PJ-307. The RP2350B redesign
(17 Dec 2026) removes the Nano clone (about 4 USD) and the TM1637 / display (about 1 USD) and adds the RP2350B, flash,
ES8388, 2 x NE5532 and their passives, the 2.0 in panel (3.51 USD), its connector, the encoder and the inductor:
about +8 USD per brick and 3 more Extended fees (+9 USD per order). Estimate: recount from the BOM before ordering.

Plus a Raspberry Pi Pico as SWD programmer (about 5 USD, once), shipping (roughly 25-45 USD) and 21 % VAT. The UNO
stack plan of earlier that day came to about 100 USD for the same two functions.

A standalone build of an effect brick adds two PJ-307 jacks and a DC jack, about 0.5 USD; it can then leave off the
two brick connectors (about 1.1 USD). The SS14 is on every board (0.01 USD).

## 10. Prototyping with a Raspberry Pi Pico 2

The control brick's firmware (RP2350B) is prototyped on a Raspberry Pi Pico 2 (RP2350A, 26 GPIO) or an RP2350B
board with 48 GPIO, with the same Pico SDK / Arduino-Pico core:

- First test: the master effect's cost in cycles per sample on one core (section 5): `firmware\bench-pico2` (flash
  `bench_pico2.uf2`, read the serial report). Until a Pico 2 is at hand, `firmware\bench-pico2\tools\emulate.py`
  gives an emulated estimate (open item 18).
- A Pico 2 lacks GPIO30-47: map the encoder, buttons and ADC inputs to its free pins through one pin-map header
  (ADC on GPIO26-28 on the RP2350A). The 2.0 in display, an ES8388 board and the brick bus (5 V I2C, SEL, CLK_COUNT)
  connect as on the schematic; GPIO0-29 tolerate 5 V while the Pico is powered, its ADC pins do not.
- A breadboard adapter with the 2x13 socket connects the prototype to a brick (the brick's left edge is the header).

## 11. Open

1. (Closed 16 Dec 2026: one join per brick, section 2.)
2. Test print: two empty bricks (28 mm) with pegs (3 x 7.5 mm at z = 8, left wall), clip and the HCTL pair on scrap
   boards (header left, socket right); push together twenty times, check that the pegs centre the brick before the
   pins touch, alignment and contact. Also a panel with one pot: bushing fit, knob grip on 8.5 mm of shaft. Also the
   left-wall cover and the rear-wall openings of the standalone variant (section 1b).
3. The CTR pot's bushing diameter is not on its drawing: measure a sample for the panel hole.
4. (Closed 18 Dec 2026: the end cap is its own bare, through-hole PCB in the same order, no break-off or V-cut,
   section 1a. Still to do: draw it, with its mounting, and read the small-board charge in the calculator.)
5. (Closed 16 Dec 2026: FJ5461BH, C38183, KiCad footprint CA56-12EWA, same pinout.)
6. Ladder: the proposed values (section 2) to confirm on the prototype, with the BTN filter (1M || 10 nF since the
   16 Dec 2026 review) and debounce.
7. (Closed 17 Dec 2026: no Nano; the control brick has an RP2350B, section 5.)
8. Stock: the HCTL socket had 246 pieces at LCSC on 16 Dec 2026 (header 1458): buy them with the first order.
   Second source for the socket: Hong Cheng C22373937 (drawing not yet checked).
9. Footprints: CTR R0902, both HCTL brick connectors (header on the left edge, socket on the right edge, pin
   numbering of section 1a) and the PJ-307 jack are drawn in
   `kicad\lib\fx-parts.pretty` (16 Dec 2026), with the ES8388, TM1637 and PJ-307 symbols in `fx-parts.kicad_sym`.
   Added 16-17 Dec 2026, drawn from their datasheets: `Jack_RCA_SameSky_RCJ-01_Horizontal` (RCJ-01 rev 1.06),
   `Hirose_FH34SRJ-12S-0.5SH_1x12-1MP_P0.50mm_Horizontal` (Hirose catalog Nov 2018 p.4) and
   `L_Abracon_AOTA-B201610S` (Abracon rev A); symbols `RCA_Jack` and `Arduino_Nano_5V_in` (the latter unused since
   the RP2350B). They load in KiCad; they have not been through a board design-rules check yet (first layout).
   Still to draw: the brick board outlines with their keep-outs (with the first layout).
10. Layouts of the reverb and control bricks; firmware (RP2350B control brick, RP2040 DSP brick) and their I2C messages.
11. Socket second source Hong Cheng HC-PM254-8.5H-2x13PW (C22373937): check its drawing (row positions, body
    overhang, contact height) against section 1a before buying it.
12. Reverb layout: FX IN / FX OUT at x = 18 / 31 behind the rear pots: check the clearance to the pot bodies (about
    2 mm on paper) and the DC jack under the PCB at x = 44 against the peg bosses.
13. Firmware standalone behaviour (section 1b): RP2040 runs from its knobs with no I2C master; the control brick shows
    "no end cap" when LADDER floats. DIV- / DIV+ on a standalone DSP brick: effect select (read by the RP2040 itself, section 6).
14. Later, if more than 5 effect bricks are wanted: 2x15 connector or one MCU per brick (section 2, stack size).
15. DSP brick (section 6a): measure the ES8388 ADC -> DAC latency; the address assignment protocol and the button /
    effect I2C messages; J3 reachable from the rear wall; panel labels. (RP2040 decided 16 Dec 2026.)
16. Distortion / bitcrusher and phaser / flanger: own boards (section 8) or DSP-brick firmware (section 6a).
17. (Closed 17 Dec 2026: the four RCA jacks on the rear wall under the PCB at x 35 / 49 / 64 / 78, the DC jack moved
    to the left wall, section 1a and `docs\control-brick-layout-concept.png`. With the DC jack at the rear the four
    jacks were about 2 mm short of room.) Still to do on the case: a recess in the rear wall around each RCA barrel
    for the plug's outer sleeve, and the left-wall opening for the DC jack. Still to confirm: the DC-005 body size,
    and the LCSC numbers (C4992378 white, C4991691 red) and stock on the listings before ordering.
18. Control brick master effect on one RP2350 core: **emulated 17 Dec 2026, fits.** The DSP brick's own compiled
    code (`firmware\bench-pico2`, heaviest knob settings) run in the Unicorn emulator as a Cortex-M33, instructions
    counted and converted to cycles with the M33 timings (`firmware\bench-pico2\emulation-results.txt`):

    | Effect | Instructions per frame | Cycles per frame | Share of one core at 150 MHz |
    | --- | --- | --- | --- |
    | reverb hall | 1318 | 1290-1723 | 41-55 % |
    | reverb plate | 656 | 587-847 | 19-27 % |
    | delay stereo / ping-pong | 179 | 169-226 | 5-7 % |

    All of it runs from SRAM. Not modelled: SRAM contention from the other core and DMA, interrupts: count it as
    +-25 %; even then the hall stays under about 70 %. The DSP brick's RP2040 core runs the same hall at about
    53 % at 200 MHz. Still open: confirm on a Pico 2 (`bench_pico2.uf2`) when one is at hand.
19. Display: tail direction and pin order worked out from the drawings (section 5, Display; J8 moved to the left of
    the panel, 17 Dec 2026). Still to check with a panel in hand: the "1" printed on the tail matches the drawing, the
    20.7 mm length and exit position, the bend, the lid pocket with its slot and window, and the cradle height.
20. Encoder EC11E: its bushing stands higher above the PCB than the CTR pot's 11.5 mm; check against the panel
    (lower it in a PCB cut-out, use a shorter-bushing variant, or accept a few mm above the panel).
21. Power: the L78M05 dissipates about 1.0 W at about 150 mA on +5V (estimate). Measure the load on the prototype;
    if it runs hot, a 12 V -> 5 V buck (Basic part, layout away from the audio) instead.
22. RP2350B: crystal start-up with the X322512MSB4SI / 33 pF (Raspberry Pi recommends the ABM8-272-T3 / 15 pF), and
    the GPIO current from the 5 V pull-ups during power-up (section 5).
23. Control brick reverse-polarity diode: SS14 (1 A) or SS34 (C8678, Basic, 3 A, same footprint) for about 0.7 A
    with five DSP bricks (section 5, Power). Decide before the order.
24. AMS1117-3.3 on both DSP brick and control brick with ceramic output capacitors only: check for oscillation on
    the first boards (scope on +3V3); add a small tantalum or series resistance if it rings.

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
