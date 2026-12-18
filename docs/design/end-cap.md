# End cap: design description

| Doc | Board revision | Status | Date |
| --- | --- | --- | --- |
| DES-CAP | not drawn | Decided 18 Dec 2026; to draw | 18 Dec 2026 |

The right end of every stack: closes the audio loop and the position ladder. Its own bare PCB (13 x 46 mm), through
hole only, ordered in the same JLCPCB cart as the bricks, no assembly ([ADR-011](../decisions/ADR-011-end-cap-pcb.md)).
Requirements CAP- in [requirements](../requirements.md).

## Circuit

- **J1:** brick connector pin header (HCTL PZ254-2-13-W-8.5, C2894993), right angle, hand-soldered, on the left edge
  as on an effect brick (footprint `fx-parts:BrickConn_HCTL_2x13_RA_Header_LeftEdge`).
- **Three traces, no components:**
  - pin 1 CHAIN_L to pin 5 RET_L
  - pin 3 CHAIN_R to pin 7 RET_R
  - pin 21 LADDER to D GND (pins 9, 10, 13, 16)
- No resistor: the control brick's 4.7 k sense resistor limits the current to about 0.7 mA, and with no effect brick
  LADDER reads 0 V (zero bricks).
- The other pins are soldered for strength only.

## Mechanics

Per [ICD-2](../interfaces/ICD-2-brick-mechanics.md#6-end-cap-pcb-13-x-46): 18 mm body, the 2 alignment pegs on its
left wall, mounting in the strip x 6-13 (proposal: two M2.5 holes at about (9.5, 10) and (9.5, 28), or printed posts
and a clip). Silkscreen "END CAP", the revision and the order-number location.

## Manufacturing

The 13 mm side is under 3 cm: JLCPCB adds its small-board charge (not published; read it in the calculator) and
about 0.05 USD per board for deburring.
