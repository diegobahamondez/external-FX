# Enclosure plan: three ways to case the effects in print

> **Archived record** (moved here on 18 Dec 2026, content unchanged). The decision it led to is [ADR-001](../ADR-001-bricks-enclosure.md). References to `stack-interface.md` sections are mapped in `docs/stack-interface.md`; anything about an Arduino Nano was superseded by ADR-008.

**Decided 16 Dec 2026: plan B, bricks**, with an Arduino Nano on the control brick and at most 4 pots per effect brick.
The standard is written in `docs\stack-interface.md` (the contract); this file keeps the comparison that led to it.
Pictures: `docs\enclosure-3-plans.png` (the three cases), `docs\enclosure-3-plans-wiring.png` (how each is wired),
`docs\enclosure-concept.png` (plan A in detail).

## What is wrong with the current stack

- Every effect board needs a cable up to the control board for its pots (PH-10, PH-5), with audio on it (the echo's
  WET), and the connector sits next to the audio jacks: a bundle of cables crosses the case.
- The control board carries every effect's knobs from the start: a builder with only the echo still pays for the rest,
  and a new effect needs a new control board.
- 8.5 mm between boards: no room for case walls, nothing taller than 6.5 mm.

The echo board as built (11 Dec) is not a reference for the case. It stays usable on the bench.

## Common to all three plans

- **One board per effect, one control unit.** The control unit has the display, TAP, SYNC, AUTO, TEMPO, the DC jack
  and an **Arduino Nano** (same ATmega328P and firmware as the UNO; the UNO is no longer needed).
- **Each effect carries its own knobs and DIV buttons.** Nothing on the control unit depends on which effects exist.
- **A small digital bus** replaces the UNO header pins: 12 V, ground, I2C, SYNC_OFF (was D4), CLK_COUNT (was D5), a
  CLK_OFF line per position (was D6 / D7) and a DIV-button line per position read by the Nano's analog pins. No audio
  on the bus wires (plan B and C route audio on separate, dedicated pins of their connectors).
- **Boards 100 mm or less on each side** (JLCPCB's 2 USD price), parts on top, as many hand-soldered parts as before.
- **Pots: the panel-pot standard of `stack-interface.md` 3 stays** (upright CTR 9 mm linear, Bourns PTV09A-4 log).
- Audio ground meets digital ground at one point per board, as now. Plan B needs one more rule (see B).

## Plan A: Tower (vertical tiers, knobs on the front)

Each board lives in a printed tier 110 x 92 x 28 mm. Knobs and DIV buttons come out of the tier's front, IN / OUT jacks
out of the rear, and a 2x8 ribbon jumper inside joins each tier to the one above. The control tier sits on top with its
controls on its top face.

- Knobs on a vertical face need a small upright **front strip PCB** joined to the main PCB with a 90 degree header
  (drawn as a break-off part of the same board; whether JLCPCB keeps the single-design price is to confirm), or
  right-angle pots, which cost 3-5 x more at LCSC and are scarce.
- Tiers locate on a lip and screw together (M3 into heat-set inserts). Adding an effect: lift the control tier, screw
  the new tier on, plug the ribbon, add one patch cable at the rear.
- Audio: short 3.5 mm patch cables at the rear (send -> BPM IN, THRU -> first effect, OUT -> next IN ...).
- Size with three effects: **110 x 92 x 125 mm**. Smallest footprint on the desk.
- Weak points: knobs face forward, not up like the mixer's; 13 mm between knob rows; three patch cables at the rear.

## Plan B: Bricks (side by side, knobs on top, they plug into each other)

Each effect is a small box, 64 x 100 x 40 mm, with its knobs and buttons on top like the mixer's. Bricks push together
sideways: a 2x10 right-angle header on each brick's right wall plugs into a socket in the next brick's left wall, with
printed guides and a clip under the base. The control brick (100 x 100 mm) is at the left, a small **end cap** at the right.
(As planned. Decided since: 2x13, socket on the RIGHT wall and header on the LEFT wall, with alignment pegs; see
`stack-interface.md` sections 1 and 1a and `docs\connector-research.md`.)

- **No cables at all.** The connector carries the bus *and* the audio: the audio enters each brick from the left,
  goes through the effect and leaves to the right; a return pair carries it back unchanged; the end cap joins the two.
  The mixer's SEND and RETURN both plug into the control brick. Effect order = brick order.
- **Bricks know their position by themselves**: the position lines (CLK_OFF n, DIV buttons n) shift by one pin at every
  joint, so the first brick after the control always sees line 1. No jumpers, any order.
- Upright pots straight on the main PCB, under the top panel: no front strip, the simplest boards of the three.
- Unlimited: add bricks to the right. Each brick prints on any printer (about 64 x 100 mm).
- Size with three effects: **301 x 100 x 40 mm**, about the depth of the Xone:43 and a third of its width.
- Weak points: the connectors must line up across printed parts (guides with chamfers, to prove on a test print);
  audio crosses every joint (gold-plated contacts, ground pins between audio and digital); with audio and digital
  grounds both running through the chain, they may meet only once, on the control brick (an effect brick then keeps
  them separate: a change from the echo's single local join, to check against its circuits).

## Plan C: Dock + cartridges (one dock, cards drop in)

A printed dock, 330 x 120 x 42 mm, holds the control section on the left (display, buttons, Nano, all jacks) and four
bays. Each effect is a **cartridge**: its board with a printed top plate and the knobs, dropped into a bay and slid
back onto a socket on a **backplane** along the dock's rear wall. An empty bay takes a blank cover.

- **No cables, nothing to configure.** Each card grounds a PRESENT pin. A CD4052 analog switch per slot on the
  backplane (Preferred Extended at JLCPCB: no loading fee, 0.28 USD) routes the audio through the card when it is
  there and around the slot when it is not. The Nano reads the PRESENT pins and shows the chain on the display.
- Swap or reorder effects by moving cards. Effect order = slot order.
- Upright pots straight on the card's PCB, like plan B.
- Most "finished product" feel: one solid unit, cards in or out in seconds.
- Size: **330 x 120 x 42 mm** whatever the number of effects. Four slots (echo, delay, reverb and one of the two
  future effects); a fifth needs a second dock.
- Weak points: the dock is longer than most print beds (Bambu A1 256 mm, Prusa MK4 250 mm): it prints in two parts
  joined with screws. The backplane (about 240 x 30 mm) is over 100 mm long, so it costs more than 2 USD. The
  CD4052 on a 12 V single supply needs the backplane audio biased at mid-supply (DC-blocked on each card). First
  purchase includes the whole dock even for one effect.

## Comparison

| | A Tower | B Bricks | C Dock |
| --- | --- | --- | --- |
| Knobs | facing forward | **on top, like the mixer** | **on top, like the mixer** |
| Desk area, 3 effects | **110 x 92 mm** (125 tall) | 301 x 100 mm | 330 x 120 mm |
| Cables between effects | 3 patch cables + ribbons inside | **none** | **none** |
| Adding an effect | unscrew top, add tier | **push a brick on** | **drop a card in** (4 slots max) |
| Change the effect order | re-patch | move bricks | move cards |
| Extra electronics | front strip + 2 headers per board | 2 side connectors per brick, end cap | backplane + 4 CD4052 |
| Board complexity | front strip at 90 degrees | **simplest** | simple |
| Printing | 4 medium prints + base | **small prints, any printer** | dock in 2 parts + small card tops |
| Extra cost (rough) | about the same as today | about +1 USD per brick, +2 USD end cap | about +10-15 USD for dock and backplane, once |
| Starting with one effect | control + 1 tier | **control + 1 brick + end cap** | whole dock + 1 card |
| Main risk | knob spacing, strip joint | connector alignment in print, grounds | big print, backplane cost |

Costs are rough (16 Dec 2026), against the current estimate of about 100 USD for control and reverb boards, 3 built.

## Recommendation

**Plan B, Bricks.** It is the only one that is at the same time cable-free, unlimited and cheap to start with, its
knobs face up like the mixer's, and its boards are the simplest (no front strip, no backplane). Its two risks can be
tested before any board is drawn:

1. Print two empty bricks with the guides and a pair of 2x10 right-angle connectors on scrap boards: push them
   together twenty times, check alignment and contact.
2. Decide the ground scheme on the echo v2 schematic (audio and digital grounds meeting only on the control brick).

Plan C is the most polished if you prefer a fixed four-slot unit; plan A if desk space matters most.

## Decisions (16 Dec 2026)

1. Plan B, bricks.
2. Arduino Nano clone on the control brick; an Arduino Mega for prototyping (`stack-interface.md` 10).
3. Effect brick 64 x 100 mm, at most 4 pots, 2 DIV buttons and an LED. Height set to 28 mm by the brick
   standard (`stack-interface.md` 1a, `docs\brick-standard.png`).

Refinements made while writing the standard: the brick connector became 2x13 (audio, bus, a ladder for the DIV
buttons, five shifting SEL lines), and the bricks find their position without jumpers.

Later on 16 Dec 2026:

4. Connector genders swapped: pin header on the left wall, socket on the right wall, with 2 alignment pegs
   (3 x 7.5 mm, z = 8) on the left wall and holes on the right (`docs\connector-research.md`). No hot-plugging.
5. Up to 5 effect bricks per stack (five SEL lines), so a full stack is about 438 mm wide.
6. Every board also works standalone (`stack-interface.md` 1b). The case needs a body variant with 3 rear-wall
   openings (FX IN, FX OUT, DC) and a printed left-wall cover that clips onto the pegs.
