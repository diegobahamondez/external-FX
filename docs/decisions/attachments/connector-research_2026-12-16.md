# Brick connector research (16 Dec 2026)

> **Archived record** (moved here on 18 Dec 2026, content unchanged). The decision it led to is [ADR-002](../ADR-002-brick-connector.md). References to `stack-interface.md` sections are mapped in `docs/stack-interface.md`; anything about an Arduino Nano was superseded by ADR-008.

Question: can line-level audio go through the 2x13 2.54 mm brick connector, and is there something better?

## 1. Audio through the current HCTL 2x13 header/socket — OK

| Check | Result |
|---|---|
| Contact resistance | ~20 mOhm per contact. Worst path is 6 joints (control + 4 bricks + cap) into the ~10k input load: about -0.0002 dB. Negligible. |
| Crosstalk | The nearest noisy line (CLK_COUNT, pin 19) is 12.7 mm from the audio pins, with 2 GND pins in between. Estimate ~0.5 mV of coupling against a 1096 mV line peak, which is far below the noise floor once filtered. Even 1 pF of direct adjacency would give only ~23 mV edge spikes, and the pinout avoids that. |
| Grounding | Audio pins 1/3/5/7 alternate with GNDA 2/4/6/8, so each signal has its own return pin. Good. |
| Current | VIN on 2 pins (11/12) at ~3 A per pin. Fine for the expected <1 A stack. |

Conclusion: the electrical side is not the problem. The risks are mechanical and in handling:

1. **Exposed live male pins.** The control brick has the header (male) on its right edge, so with no brick attached it presents bare pins carrying +12 V. Every brick's right edge does the same when it is the last one.
2. **Alignment.** Mating depends on how accurately the printed walls hold the PCBs. An offset of one pitch (2.54 mm) shorts VIN to SDA/SCL and SEL lines.
3. **Mating life.** Cheap tin or gold-flash headers are rated for roughly 30 to 100 cycles and the sockets lose grip over time.
4. **Hot-plugging** while powered: the pin lengths are all equal, so there is no make-first ground.

## 2. Alternatives considered

| Option | Pros | Cons | Verdict |
|---|---|---|---|
| **A. Keep 2x13 2.54 mm, swap the genders** (socket on the right edge, header on the left) | Same parts and cost (~0.25 to 0.40 USD per side), hand-solderable THT, no new footprints needed beyond mirroring. Power flows left to right, so the exposed end of the chain is always a *female* socket (touch-safe), and each male header only becomes live once it is inserted. | Still needs printed guides for alignment, and the mating life is limited. | **Recommended for v1** |
| B. Shrouded/keyed box header (C19632, C19193827) + IDC-style mate | Keyed and polarised. | Right-angle box headers only mate with a cable (IDC). A board-to-board mate needs a separate socket, so this does not fit side-by-side bricks. | Rejected |
| C. USB-C plug/receptacle as board-to-board (e.g. receptacle ~0.52 USD 24-pin; plug: Molex 2188470001 C19803051, Wit-Area mid-mount plugs) | Rated for 10,000 cycles, self-aligning, shielded, 5 A VBUS, compact. 24 pins = 16 signals + 4 GND + 4 VBUS, exactly our bus. | Fine-pitch SMD that JLC has to assemble (Extended part fees). Plugs are scarce and expensive on LCSC. Users may plug real USB devices or chargers into a port carrying 12 V and non-USB signals. Rigid alignment: two plugs per brick fight the printed case tolerances. | Maybe for v2, not now |
| D. Magnetic pogo connectors (Hong Cheng HC-CX-PH254-1x8 C56314393 etc.) | Very nice user experience: snap together, no wear. 30 to 50 mOhm is fine for audio. | Off-the-shelf parts only go up to 8 positions. We would need 3 to 4 per side or a reduced bus. Expensive (~1 to 3 USD per pair), and the magnets need a polarity design. | Only if the bus shrinks |
| E. PCB card-edge (gold fingers + edge socket) | Robust, keyed. | Gold-finger option adds ~USD 20 per order at JLC, edge sockets are pricey, and it needs PCB protrusion through the wall. | Rejected for cost |

## 3. Recommendation for v1 (accepted and applied 16 Dec 2026)

Applied in `docs\stack-interface.md` (sections 1, 1a, parts table), `docs\brick-standard.png` (v0.2, drawn by
`docs\tools\draw_brick_standard.py`), the footprints `BrickConn_HCTL_2x13_RA_Header_LeftEdge` and
`BrickConn_HCTL_2x13_RA_Socket_RightEdge` (old right-header / left-socket footprints removed), and both schematics
(control J2 = socket; reverb J1 = header, J2 = socket). Pegs at z = 8 under the PCB, not mid-height (a peg hole at
z 14 would hit the PCB).

- **Swap genders:** PM254 socket on the RIGHT edge, PZ254 header on the LEFT edge. The control brick then has only a socket (right), the end cap only a header (left), and effect bricks have a header on the left and a socket on the right.
- **Mechanical keying in the case:** a tongue/groove or two 3 mm guide pegs on the brick side walls that engage before the pins touch, so an offset-by-one mate is impossible. Lead-in chamfer on the wall opening.
- **Buy gold-plated contacts** where the price difference is small. Second source for the socket: Hong Cheng HC-PM254-8.5H-2x13PW (C22373937), because HCTL C2897433 has only 246 in stock.
- **Rule: no hot-plugging.** Add it to the README. Optionally, a PTC fuse on VIN in the control brick limits damage from a mis-mate (already cheap: about 0.05 USD).
- Revisit USB-C or magnetic pogo for v2 once the bus is frozen.
