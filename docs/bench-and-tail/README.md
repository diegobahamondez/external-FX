# Open items 18 and 19 (17 Dec 2026)

## 18. Master effect on one RP2350 core

**Emulated 17 Dec 2026** (`firmware/bench-pico2/tools/emulate.py`, results in
`firmware/bench-pico2/emulation-results.txt`): hall reverb 1290-1723 cycles per frame = 41-55 % of one core at
150 MHz, plate 19-27 %, delays 5-7 %. Fits; +-25 % (no SRAM contention or interrupts modelled).
Still to confirm on a Pico 2: `firmware/bench-pico2/bench_pico2.uf2` (see `firmware/bench-pico2/README.md`; fixed
17 Dec 2026, it would have hung on the RP2350's software spinlocks). Recorded in `docs/stack-interface.md` item 18.

## 19. Display tail direction, worked out from the drawings

![Tail entry](display-tail-entry.png)

Sources: `docs/reference/HS20HS072RX_C5329582.pdf` p.10 (`HS20HS072RX_outline_p10.png`),
`docs/reference/Hirose_FH34SRJ.pdf` p.3-4, footprint `fx-parts:Hirose_FH34SRJ-12S-0.5SH_1x12-1MP_P0.50mm_Horizontal`.

- The tail leaves a **short (36.2 mm) edge** of the panel, roughly centred, 20.7 mm past the glass, contacts 3.5 mm
  long. The layout concept has the panel landscape with J8 at the front **long** edge: the tail is not there.
- Display face up, tail pointing left: panel pin 1 is at the rear (top in the drawing's front view; the back view
  shows the mirror, 12 above 1). The FH34SRJ contacts top and bottom, so the contact face does not matter.
- Folding the tail (down, forward, back) never changes the left-right order seen from above; only the
  connector's rotation does. With the footprint (contact 1 at +x, FPC from +y) and panel pin n = J8 pin n:
  - **A. Tail travels away from the panel into J8: pin order correct.** J8 mouth about 11-16 mm past the glass
    edge (drop about 7.5 mm: 7 mm cradle + 1 mm foam, about 3 mm inserted).
  - **B. Tail U-turns and enters J8 under the panel: pin order reversed** (would need J8 pin n = panel pin 13 - n).
- Proposed: tail out of the left short edge, J8 in the MCU zone at about (7-10, 66), mouth facing +x (the panel),
  pin 1 to the rear. Short SPI run to the RP2350, display wiring kept off the audio under the panel. The panel's
  image orientation is a MADCTL setting, so the panel may also sit rotated 180 degrees if the layout prefers the
  right edge (encoder and J2 make that side tighter).
- Lid: the pocket needs a slot on that short edge for the tail, and the cradle must leave the bend free.

Recorded in `docs/stack-interface.md` (section 5, Display; 1a; item 19).
Still to confirm with a panel in hand: the "1" printed on the tail matches the drawing, the 20.7 mm length and
the exit position, and the bend.
