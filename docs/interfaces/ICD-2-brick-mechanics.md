# ICD-2: Brick mechanics (brick standard v0.2)

| Doc | Revision | Status | Date |
| --- | --- | --- | --- |
| ICD-2 | 1.3 | Agreed (test print pending, OI-2) | 18 Dec 2026 |

1.3: control brick panel with three knobs, display 12 mm to the left, its SMD parts on the bottom side (ADR-015).

1.2: brick connector 6.53 mm further back on every brick (pin 1 at y = 10.00) so the control brick gets an M3 hole
in its front-right corner; end cap PCB 13 x 46; control-brick holes in all four corners, encoder and buttons / LEDs
moved; DC jack 5 mm back (centre y = 35).

Sizes, heights and positions every board and every printed body must respect. Drawing: `docs/brick-standard.png`,
drawn by `docs/tools/draw_brick_standard.py` from these numbers. Derived from the CTR R0902 pot drawing
(`docs/reference/CTR_R0902_C18213417.pdf`) and the HCTL connector pair
(`docs/reference/HCTL_PZ254-2-13-W-8.5_C2894993.pdf`, `docs/reference/HCTL_PM254-2-13-W-8.5_C2897433.pdf`).
Rationale: [ADR-001](../decisions/ADR-001-bricks-enclosure.md), [ADR-002](../decisions/ADR-002-brick-connector.md).

## 1. Coordinates

- **PCB coordinates:** mm, origin at the PCB's front-left corner, x to the right, y towards the rear. In KiCad,
  draw the front edge at the bottom.
- **Heights z:** from the bottom of the body.

## 2. The stack

- From left to right: **control brick**, up to 5 **effect bricks** in any order, **end cap**. Effect order = brick
  order. Adding an effect: unclip the end cap, push the brick on, clip the end cap back.

| Body | Outside (W x D x H) | PCB |
| --- | --- | --- |
| Effect brick | 64 x 100 x 28 mm | 59 x 95 mm |
| Control brick | 100 x 100 x 28 mm | 95 x 95 mm |
| End cap | 18 x 100 x 28 mm | 13 x 46 mm |

- Full stack with 5 bricks: 100 + 5 x 64 + 18 = 438 mm wide.
- Knobs and buttons on the top face, like the mixer's. No cables between bricks; no jack on an effect brick in a
  stack.
- Bricks align on two printed pegs that engage before the pins touch, and lock with a clip under the base.
- Printed in PETG. Every part fits any common printer bed. Walls and floor 2.0 mm, PCB 0.5 mm from the walls.

## 3. Heights (every brick)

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
- Below the PCB: only through-hole leads (2 mm max), except on the control brick (DC jack and four RCA jacks,
  12 mm max; the RCA jacks are 12.0 mm tall, 0.9 mm above the floor; and its SMD parts, 6 mm max, section 5).

## 4. Effect brick (PCB 59 x 95)

| Item | Position (x, y) | Part |
| --- | --- | --- |
| Knob 1 / knob 2 (rear row) | (16, 73.5) / (43, 73.5) | CTR R0902 or Bourns PTV09A-4, pins towards the front (7 mm), pin 1 = CCW end |
| Knob 3 / knob 4 (front row) | (16, 45.5) / (43, 45.5) | same |
| DIV- / DIV+ | (16, 15.5) / (43, 15.5) | TS-1187A-B-A-B (C318884, Basic, SMD 5.1 x 5.1 mm) under a printed cap |
| LED | (29.5, 15.5) | 0805 SMD (Basic) under a clear printed light pipe |
| Mounting holes | (29.5, 5), (4, 91), (55, 91) | M3, 3.2 mm, keep 7 mm diameter clear; printed bosses with heat-set inserts |
| Brick connector, left | header, rows at x = 2.16 / 4.70, y = 10.00 + 2.54 n | body overhangs the PCB edge by 2.2 mm into the wall, pins stand 5.7 mm out of the wall |
| Brick connector, right | socket, rows at x = 59 - 7.96 / 59 - 10.50, same y | body overhangs by 2.2 mm into the wall |
| Alignment pegs | left wall (header side): 2 pegs, 3 mm diameter, standing **7.5 mm** out of the wall with a 1 mm chamfer; right wall: 2 holes 3.3 mm, 9 mm deep in a printed boss; rear half (y about 60 and 85), **z = 8** (under the PCB) | printed |

- The pegs are 1.8 mm longer than the pins: they centre the brick before any pin touches (no offset-by-one mate)
  and protect the pins when a brick is set down. Keep x 52-59 under the PCB free at y 55-90 for the hole bosses
  (control brick: x 88-95).
- Connector faces sit 0.3 mm behind the outer wall surface: the walls touch first, the pins engage 5.4 mm.
- The connector occupies y 8.5-41.9 on both edges. Keep the left 6 mm and the right 12 mm of the PCB clear of other
  parts along that span.
- Since 1.2 the connector reaches the front knob row: knob 4's pins (y about 38.5, x up to about 45.5) and body sit
  next to the socket's inner pin row (x = 48.5, pins up to y = 40.48). Check pot body and pads against the socket on
  the first effect-brick layout; move the front knob row back or 1-2 mm left if it does not fit (OI-33).
- Knob pitch 27 mm across, 28 mm between rows, 15 mm knobs. Unused knob positions stay empty (panel without a hole).
- **At most 4 pots, 2 DIV buttons and 1 LED** per effect brick. An effect needing more gets a shift function on its
  DIV buttons, not a wider brick.
- Free for the circuit: the rest of the PCB, about 5600 mm2 minus the keep-outs.

## 5. Control brick (PCB 95 x 95)

Positions to refine within 5 mm on its layout ([ADR-015](../decisions/ADR-015-control-panel-knobs.md)). **Top side:
the panel only**, every part through hole and hand-soldered. **Bottom side: every SMD part** (JLCPCB Economic PCBA on
that side) beside the RCA and DC jacks. One job per wall: **rear** = four RCA jacks and the SWD header behind a slot,
**left** = DC jack (no brick connector there), **right** = brick socket.

| Item | Position (x, y) |
| --- | --- |
| Knobs LEVEL / FEEDBACK-DECAY / TONE: CTR R0902 pots (as the effect bricks), pins to the front | shafts at (14, 15) / (34, 15) / (54, 15): 20 mm apart; knobs 15 mm diameter at most |
| TAP: 6 x 6 x 13 mm switch under a 12 mm printed cap | (75, 15) |
| SYNC / AUTO: 6 x 6 x 13 mm switches | (20, 35) / (42, 35) |
| LEDs, 3 mm, top 9.0 mm above the PCB (4 mm spacer) | SYNC (28, 35), AUTO (50, 35), POWER (66, 35), BEAT (75, 27) above TAP |
| Display module HS20S010B (PCB 63.2 x 36.2, 2.5 mm thick at most), header edge to the left | module x 2.5-65.7, y 48.0-84.2; visible area x 10.5-51.4, y 50.5-81.1 (centre (31.0, 65.8)) |
| Display header J8, 1 x 10 at 2.54 mm | x = 4.5, pin 1 at the front: y = 54.67 + 2.54 (n - 1), pin 10 at y = 77.53 |
| Display standoff holes H4-H7, M2.5 (2.7 mm) | (5.5, 51.0), (62.7, 51.0), (5.5, 81.2), (62.7, 81.2): 57.2 x 30.2 apart, keep 6 mm diameter clear on both sides |
| Encoder (EC11E, push): BEAT and menu | shaft at (80, 66), right of the display |
| FX IN L / FX IN R / FX OUT L / FX OUT R: RCA jacks under the PCB, rear wall | x = 35 / 49 / 64 / 78, leg row at y = 92.5, bodies y 85.5-92.5, barrels 5 mm past the PCB edge |
| SWD header J7 (right angle), rear wall behind a slot | about x 16, y 92 |
| DC jack (DC-005, about 9 x 11 x 14 mm, to confirm), under the PCB, left wall | centre y = 35 (body x 0-14, y 30.5-39.5) |
| Mounting holes, M3 | (4, 4), (91, 4), (4, 91), (91, 91): one in each corner, 7 mm diameter clear |
| Brick connector (socket only) | right edge, as on the effect brick (pin 1 at y = 10.00); its body starts 1 mm behind the front-right hole's keep-out |

- Heights: the pots and switches reach the panel as on the effect bricks (pot bushing flush with the panel top,
  switch actuator 1.5 mm above it, under a printed cap); LED tops at the panel underside, under a 3.1 mm hole.
- Bottom side: SMD parts 6 mm high at most (the floor is 12.9 mm below the PCB), clear of the RCA bodies
  (x 29.5-83.5, y 85.5 to the edge), the DC jack (x 0-14, y 30.5-39.5) and the display standoffs' screw heads.
- RCA jacks: body 11.0 W x 12.0 H x 14.5 D, jack centre 6.6 mm from the board: too tall for the 9.5 mm above the
  PCB, so they hang under it (footprint on the B side); jack centre at z = 8.3 mm. The rear wall needs a recess
  around each barrel (about 2.5 mm stands out of the 2 mm wall otherwise, too little for a plug's outer sleeve).
- Display mounting: the module screws to the PCB on four M2.5 x 7 mm standoffs, so it is held with or without a
  case. Its glass top is then at 7 + 2.5 = 9.5 mm, the panel underside. The lid needs only a window over the visible
  area, about 42.9 x 32.6 mm (x 9.5-52.4, y 49.5-82.1); a thin foam gasket around it takes up the module's
  thickness tolerance. No pocket, slot or cradle.
- Encoder bushing stands higher above the PCB than the pot's 11.5 mm: check against the panel (OI-20).


## 6. End cap (PCB 13 x 46)

- J1 brick connector header on the left edge, as on an effect brick, with the 2 alignment pegs on the body's left
  wall. The PCB is 46 mm deep so the header (y 8.5-41.9) fits on it.
- The strip x 6-13 beside the connector keep-out is free for mounting. Proposal: two M2.5 holes at about
  (9.5, 10) and (9.5, 28), or printed posts and a clip (to settle on its layout).
- Silkscreen "END CAP", the revision and the order-number location.

## 7. Standalone case variant

- A standalone effect brick uses a body variant with 3 rear-wall openings (FX IN, FX OUT, DC; same parametric body,
  openings on) and a **printed left-wall cover** that clips onto the 2 pegs. The cover is required when the header is
  fitted (+12 V on its pins).
- Standalone parts on an effect brick PCB: FX IN / FX OUT 3.5 mm jacks at the rear edge, x = 18 / 31 (13 mm pitch,
  12 mm wide jacks), between the rear M3 holes and behind the rear pots (y 81-95; check the pot body at layout).
  DC jack under the PCB at the rear edge, x = 44 (12.9 mm free below, clear of the peg bosses at x 52-59).
