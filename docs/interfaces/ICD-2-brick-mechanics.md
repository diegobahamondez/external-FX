# ICD-2: Brick mechanics (brick standard v0.2)

| Doc | Revision | Status | Date |
| --- | --- | --- | --- |
| ICD-2 | 1.7 | Agreed (test print pending, OI-2); control-brick size Proposed (OI-35) | 23 Dec 2026 |

1.7: control brick rev 0.8 left edge rearranged (front to rear): POWER LED D2, BOOT SW5, USB-C J9, SWD J7, so J7
sits next to the MCU. USB-C opening centre y = 29.0 (was 31.5), BOOT pinhole y = 20.0 (was 42.5), POWER LED body
centre (3.0, 13.0) (was pad 1 at (6.7, 42.5)), J7 pin 1 at (2.0, 44.8) (was (2.5, 21.3)); positions in section 5.

1.6: control brick rev 0.8 layout: DC jack J1 1.85 mm further left (barrel axis x = 11.9 on the 100 x 100 PCB) and
the four RCA jacks 0.7 mm further right (x = 32.7 / 50.7 / 68.7 / 86.7, still 18 mm apart), for more room between
J1 and FX IN L; positions and clearances in section 5.

1.5: control brick rev 0.8 (ADR-017): PCB may grow to 100 x 100 mm, body and positions to follow at layout (OI-35);
USB-C J9 on the left wall; BOOT button (side push) through a pinhole in the left wall; J7 pads only, along the left
edge; relay K1 and TVS D9 hand-soldered under the PCB, J9 SMD (3.2 mm high, JLCPCB-assembled); an FX ON button and LED on the panel.

1.4: control brick: DC jack to the rear wall, SWD header to the front-left (vertical, reached with the lid off), RCA
jacks 18 mm apart, corner holes 3.5 mm from the edges (ADR-016); panel: buttons and LEDs in front, knobs behind,
TAP a 12 x 12 mm Omron B3F next to the front-left hole.

1.3: control brick panel with three knobs, display 12 mm to the left, its SMD parts on the bottom side (ADR-015).

1.2: brick connector 6.53 mm further back on every brick (pin 1 at y = 10.00) so the control brick gets an M3 hole
in its front-right corner; end cap PCB 13 x 46; control-brick holes in all four corners, encoder and buttons / LEDs
moved; DC jack 5 mm back (centre y = 35).

Sizes, heights and positions every board and every printed body must respect. Drawing: `docs/brick-standard.png`,
drawn by `docs/tools/draw_brick_standard.py` from these numbers. Derived from the CTR R0902 pot drawing
(`docs/reference/CTR_R0902_C18213417.pdf`) and the HCTL connector pair
(`docs/reference/HCTL_PZ254-2-13-W-8.5_C2894993.pdf`, `docs/reference/HCTL_PM254-2-13-W-8.5_C2897433.pdf`).
Rationale: ADR-001, ADR-002.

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

Positions to refine within 5 mm on its layout (ADR-015). **Top side:
the panel only**, every part through hole and hand-soldered. **Bottom side: every SMD part** (JLCPCB Economic PCBA on
that side) beside the RCA and DC jacks. Every cable at the **rear** = four RCA jacks and the DC jack (ADR-016);
**left** = nothing (no brick connector there); **right** = brick socket.

| Item | Position (x, y) |
| --- | --- |
| Knobs LEVEL / FEEDBACK-DECAY / TONE: CTR R0902 pots (as the effect bricks), pins to the front | shafts at (20, 37) / (40, 37) / (60, 37): 20 mm apart, behind the buttons; knobs 15 mm diameter at most (front edge y = 29.5, 5 mm before the display window) |
| TAP: Omron B3F-5050, 12 x 12 mm tactile, square plunger 7.3 mm above the PCB, under a printed cap | centre (16, 14), next to the front-left M3 hole: the PCB barely flexes there; a printed post on the case floor under it (bottom-side rule area x 12-20, y 11-17, no parts) |
| SYNC / AUTO: 6 x 6 x 13 mm switches | centres (40, 12) / (60, 12), in the FEEDBACK / TONE knob columns |
| LEDs, 3 mm, top 9.0 mm above the PCB (4 mm spacer) | centres: SYNC (40.3, 22) and AUTO (60.3, 22) behind their buttons, BEAT (28.3, 14) beside TAP; POWER at the front-left edge (rev 0.8: see D2 below) |
| Display module HS20S010B (PCB 63.2 x 36.2, 2.5 mm thick at most), header edge to the left | module x 2.5-65.7, y 48.0-84.2; visible area x 10.5-51.4, y 50.5-81.1 (centre (31.0, 65.8)) |
| Display header J8, 1 x 10 at 2.54 mm | x = 4.5, pin 1 at the front: y = 54.67 + 2.54 (n - 1), pin 10 at y = 77.53 |
| Display standoff holes H4-H7, M2.5 (2.7 mm) | (5.5, 51.0), (62.7, 51.0), (5.5, 81.2), (62.7, 81.2): 57.2 x 30.2 apart, keep 6 mm diameter clear on both sides |
| Encoder (EC11E, push): BEAT and menu | shaft at (80, 66), right of the display |
| FX IN L / FX IN R / FX OUT L / FX OUT R: RCA jacks under the PCB, rear wall | x = 27 / 45 / 63 / 81 (18 mm apart: room for 13 mm plugs such as the Neutrik NF2C), shell-leg and centre-contact row at y = 86.75, front-plate tab hole at y = 91.25, bodies y 85.5-92.0, barrels 5 mm past the PCB edge (corrected 18 Dec 2026: the legs are at the rear of the jack body, not the front) |
| SWD header J7 (1 x 4, 2.54 mm): pads only from rev 0.8, header soldered for bring-up | bottom side, vertical along the left edge behind J9, next to the MCU (23 Dec 2026): pin 1 at (2.0, 44.8) from the 100 x 100 front-left corner, pins towards the front (pin 4 at y = 37.2); pin 1 pad 3.3 mm from H4's 6 mm screw-head circle |
| USB-C J9 (HRO TYPE-C-31-M-12, SMD, under the PCB, body 8.9 x 7.3 x 3.2 mm), left wall (rev 0.8) | centre y = 29.0 from the front (23 Dec 2026, was 31.5), mouth 1.0 mm past the PCB edge (the front shell legs keep it from going further): the left wall is at most 1 mm thick at the opening, or the opening is recessed for the plug's overmold (proposed) |
| Display module, J8, H4-H7 and the whole panel: knobs, buttons, LEDs, encoder, TAP support area (rev 0.8, proposed) | 6 mm further left than below: module 2.4 mm from the left edge of the 100 x 100 PCB |
| DC jack J1 (rev 0.8 layout, 21 Dec 2026) | on the 100 x 100 PCB: barrel axis x = 11.9; centre pin J1.1 at (11.9, 86.4), sleeve J1.2 (11.9, 92.3), switch J1.3 (16.6, 89.4); body x 7.4-16.5, y 86.0-100.0, barrel at the rear edge |
| RCA jacks J3 / J5 / J4 / J6 (rev 0.8 layout, 21 Dec 2026) | on the 100 x 100 PCB: x = 32.7 / 50.7 / 68.7 / 86.7 (18 mm apart), leg and centre-contact row at y = 91.7, tab hole at y = 96.2; bodies x 27.2-92.3, y 90.4-105.0 (barrels 5.0 mm past the rear edge) |
| BOOT button SW5 (EVQ-P7A side push, bottom side), pinhole in the left wall (rev 0.8) | plunger at the left edge, y = 20.0 from the front (23 Dec 2026, was 42.5), between the POWER LED and J9 |
| POWER LED D2 (rev 0.8) | body centre (3.0, 13.0) on the 100 x 100 PCB (pad 1, K, at (1.73, 13.0)), at the front-left edge level with TAP: 3.5 mm from the wall's inner face (PCB 0.5 mm from the wall), 3.1 mm lid hole edge about 2 mm from it; clear of the front-left M3 hole's 7 mm circle by 4.1 mm |
| FX ON button SW6 (6 x 6 x 13 mm) and LED D6 (rev 0.8) | at layout (OI-35) |
| DC jack (DC-005, about 9 x 11 x 14 mm, to confirm), under the PCB, rear wall | centre x = 14.5 (body x 10-19, y 81-95), barrel at the rear edge |
| Mounting holes, M3 | (3.5, 3.5), (91.5, 3.5), (3.5, 91.5), (91.5, 91.5): one in each corner, 7 mm diameter clear |
| Brick connector (socket only) | right edge, as on the effect brick (pin 1 at y = 10.00); its body starts 1 mm behind the front-right hole's keep-out |

- Heights: the pots and switches reach the panel as on the effect bricks (pot bushing flush with the panel top,
  switch actuator 1.5 mm above it, under a printed cap); LED tops at the panel underside, under a 3.1 mm hole. The
  TAP cap rides on the B3F's 7.3 mm plunger, so it is about 6 mm longer than the other caps.
- TAP support: the case floor carries a 6 mm post under the TAP, touching the bottom of the PCB inside the rule
  area (x 12-20, y 11-17), so a hard tap does not flex the board. Without a case the corner standoff at (3.5, 3.5)
  does most of it.
- Bottom side: SMD parts 6 mm high at most (the floor is 12.9 mm below the PCB), clear of the RCA bodies
  (x 21.5-86.5, y 85.5 to the edge), the DC jack (x 10-19, y 81-95) and the display standoffs' screw heads.
  Rev 0.8 layout on the 100 x 100 PCB: RCA bodies x 27.2-92.3, y 90.4 to the edge; DC jack x 7.4-16.5, y 86.0 to
  the edge.
- Rev 0.8 jack clearances (courtyards, 21 Dec 2026): J1 to FX IN L J3 8.5 mm (was 6.0); J1 to the rear-left M3
  hole's 7 mm keep-out 0.15 mm (body 0.35 mm) and to H6's 6 mm screw-head circle 1.2 mm; FX OUT R J6 to the
  rear-right hole's keep-out 0.25 mm (body 0.75 mm, was 0.95 mm). The printed corner bosses must not grow past 7 mm
  diameter at the rear corners.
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
