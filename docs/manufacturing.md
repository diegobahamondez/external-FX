# Manufacturing and cost (JLCPCB)

| Doc | Revision | Status | Date |
| --- | --- | --- | --- |
| MFG | 1.0 | Agreed; prices of 16 Dec 2026, check before each order | 18 Dec 2026 |

JLCPCB makes the PCBs and assembles only the SMD parts; everything else is hand-soldered. Goal: the lowest total
cost ([ADR-012](decisions/ADR-012-manufacturing-jlcpcb.md)). Requirements MFG- in [requirements](requirements.md).

## 1. Rules for every board

1. **Economic PCBA, one side only** (the top; on the control brick the bottom, [ADR-015](decisions/ADR-015-control-panel-knobs.md)). 5 PCBs of each design, 3 assembled (the minimum is 2), 2 shipped bare as spares.
2. **JLCPCB places the SMD parts only.** Every SMD part is Basic or Preferred Extended unless no such part can do the
   job. Each Extended part costs 3.07 USD per order: list it in section 3 with its reason.
3. **Hand-soldered, through hole:** pots, brick connectors, display module, encoder, jacks, DC jack, SWD header. Their
   footprints are not marked for the assembly BOM / CPL. Bought new (LCSC, shipped with the JLCPCB order where
   possible). On the effect bricks the SMD tactile switches (TS-1187A) and 0805 LEDs are assembled; the control
   brick's panel switches, LEDs and three pots are through hole and hand-soldered (ADR-015). The parts in `old/ordered_components.csv`
   stay as prototyping spares.
4. **PCB:** 2 layers, FR-4 1.6 mm, 1 oz, green, leaded HASL, no gold fingers, castellations or V-cut. Tracks / gaps
   0.2 mm or more, via drill 0.3 mm / 0.6 mm pad or bigger. Order number in a set location on the silkscreen (free).
5. **Board size 100 x 100 mm or less.** No panels, break-off parts or V-cuts: they lose the flat price and V-cut is
   not offered with Economic PCBA. The end cap is its own bare, through-hole board in the same cart.
6. **Standalone-only parts** are DNP (left off the default BOM), boxed "STANDALONE ONLY - leave empty for a brick"
   on the schematic with the field `Build = standalone only`, and outlined "STANDALONE" on the silkscreen.
7. Same production flow as the echo: Fabrication Toolkit fields and the echo's rotation / position corrections for
   parts it shares; check JLCPCB's placement preview every order.

## 2. JLCPCB prices (read 16 Dec 2026, jlcpcb.com/help/article/pcb-assembly-price)

| Item | Economic PCBA | Standard PCBA |
| --- | --- | --- |
| Setup | 8.18 USD | 25.56 USD single side, 51.12 double |
| Stencil | 1.53 USD | 8.21 / 16.42 USD |
| Loading fee per unique part | Basic and Preferred Extended free, Extended 3.07 USD | 1.53 USD, every part |
| SMT joint | 0.0016 USD | 0.0016 USD |
| Through-hole soldering by JLCPCB | 3.58 USD per order + 0.0164 USD per joint | same |

Free-loading list used for the part choices (Basic + Preferred Extended, 1586 parts, 16 Dec 2026):
`docs/reference/jlc-basic-preferred_2026-12-16.csv`, from cdfer.github.io/jlcpcb-parts-database.

## 3. Part choices

Status in the JLCPCB library read 16 Dec 2026; confirm on each part page.

| Function | Basic / Preferred choice | Extended part and why it is worth 3.07 USD |
| --- | --- | --- |
| 5 V regulator | L78M05 TO-252 (C58069), Basic | |
| 3.3 V regulator | AMS1117-3.3 (C6186), Basic | |
| Reverse polarity | SS14 (C2480), Basic; SS34 (C8678, Basic, 3 A, same SMA footprint) for the control brick, OI-23 | |
| Op-amps, 12 V audio | NE5532 (C7426), Basic | OPA1678 (C192421) not taken: no audible gain |
| BPM detector op-amp (3.3 V) | MCP6002 (C7377), Preferred (no fee): rail-to-rail in and out, 1.8-6 V | |
| I2C level shifter (DSP brick) | BSS138 (C7420339), Preferred: lower threshold than the 2N7002 at a 3.3 V gate | |
| Crystal | 12 MHz X322512MSB4SI (C9002), Basic | |
| Flash | W25Q128JVSIQ (C97521), Basic, 16 MB | |
| SMD LEDs, R, C | 0603 / 0805 from the Basic list | |
| Codec | | ES8388 (C365736): no Basic equivalent |
| DSP brick processor | | RP2040 (C2040): no Basic equivalent |
| Control brick processor | | RP2350B (C42415655): 48 GPIO, M33 with DSP / FPU for the master effect |
| Control brick core inductor | | Abracon AOTA-B201610S3R3-101-T (C42411119): the part Raspberry Pi specifies (polarity marked) |
| Control brick optional PSRAM | | APS6404L-3SQR-SN (C5333729): footprint only, not fitted by default |

Hand-soldered parts (bought at LCSC):

| Part | LCSC | Note |
| --- | --- | --- |
| Brick connector header HCTL PZ254-2-13-W-8.5 | C2894993 | about 0.54 USD; 1458 in stock on 16 Dec 2026 |
| Brick connector socket HCTL PM254-2-13-W-8.5 | C2897433 | about 0.54 USD; only 246 in stock on 16 Dec 2026: buy with the first order (OI-8). Second source Hong Cheng HC-PM254-8.5H-2x13PW (C22373937), drawing to check (OI-11) |
| Display module HS20S010B 2.0 in IPS, on its own PCB ([ADR-014](decisions/ADR-014-display-module.md)) | C5329586 | 5.47 USD; only 81 in stock on 18 Dec 2026: buy with the first order (OI-30). Plus a 1 x 10 long-pin header and four M2.5 x 7 mm standoffs with 8 screws |
| Encoder Alps EC11E15244G1 | C370970 | |
| RCA jacks Same Sky RCJ-013 white / RCJ-012 red | C4992378 / C4991691 | about 1.4-1.8 USD each; numbers and prices from a search, confirm on the listings (OI-17) |
| 3.5 mm jack PJ-307 (standalone builds) | C2939173 | |
| DC jack XKB DC-005 | C381116 | body size to confirm (OI-17) |
| Pots | see [ADR-013](decisions/ADR-013-panel-pots.md) | CTR stock was about 800 across two LCSC numbers |

Extended parts per order: control brick 3 (RP2350B, ES8388, AOTA inductor; 4 with the PSRAM); DSP brick 2
(RP2040, ES8388); echo / delay brick as the echo v1 (PT2399 and its divider / logic parts, to recount in v2).

## 4. Cost estimate (16-18 Dec 2026)

5 PCBs of each brick, 3 assembled and completed; parts and JLCPCB fees, before shipping and VAT. The case is
filament only, about 50-70 g per brick (estimated).

| | Fixed per order | Parts per brick | 3 built |
| --- | --- | --- | --- |
| Control brick (estimate before its BOM: recount from the BOM before ordering) | 24 USD | about 22 USD | about 90 USD |
| DSP brick (from its BOM, 16 Dec 2026: 99 SMD parts, 317 joints; the W25Q128 alone is 2.57 USD) | 18 USD | 11.5 USD (8.4 SMD parts, 0.5 joints, 2.5 hand-soldered) | about 52 USD |
| End cap (bare PCB, the header only) | about 2 USD for 5 PCBs + small-board charge | 0.54 USD | about 4 USD + small-board charge |
| **Together** | | | **about 146 USD** + the end cap's small-board charge |

Plus a Raspberry Pi Pico as SWD probe (about 5 USD, once), shipping (roughly 25-45 USD) and 21 % VAT. A standalone
build of an effect brick adds two PJ-307 jacks and a DC jack (about 0.5 USD) and can leave off the two brick
connectors (about 1.1 USD). The SS14 is on every board (0.01 USD).

## 5. Order checklist

- [ ] BOM recounted, Extended parts listed in section 3 with their reason
- [ ] Stock checked for every part (especially the HCTL socket, the CTR pots, the RCA jacks)
- [ ] Footprints of new parts checked against their datasheets and through the board's design-rules check
- [ ] DRC clean; placement preview checked (rotations, polarities: RP2350B, L1 dot, LEDs, diodes)
- [ ] Order-number location on the silkscreen; STANDALONE outlines present
- [ ] Open items marked "before order" closed ([open items](open-items.md))
- [ ] Board revision and date in the title block; git tag `<board>-revA` at the order
