# ADR-014: Display as a module on its own PCB (HS20S010B)

| Status | Date |
| --- | --- |
| Accepted, supersedes [ADR-009](ADR-009-display.md) | 18 Dec 2026 |

## Context

ADR-009 chose the bare HS20HS072RX panel on a 0.5 mm ZIF (J8), held only by a pocket in the lid. The first control
bricks will run without a case for prototyping: the bare panel would then hang on its flexible tail. The display
must be easy to fix to the PCB, stay cheap, and come from JLCPCB / LCSC with the board order. The picture (2.0 in,
240 x 320, ST7789, SPI) stays as chosen in ADR-009.

## Options considered

Prices and stock from LCSC on 18 Dec 2026.

| Option | Verdict |
| --- | --- |
| HS20HS072RX bare panel on the FH34SRJ ZIF (C5329582 + C424659, 3.55 USD + the ZIF) | held only by the lid: unusable without a case |
| **HS20S010B (C5329586, 5.47 USD, 81 in stock)**: the same 2.0 in IPS ST7789V2 glass on a 63.2 x 36.2 mm PCB, 4 corner holes, 10-pin 2.54 mm header, backlight switch on board | same picture and firmware; screws down; no ZIF and no Extended part |
| JLCLAB LCKFB-st7789-2.0inch-screen (C53184555, 7.67 USD, 1362 in stock) | same glass with screw holes, but carries an unused touch controller, light sensor and 3 buttons |
| HS180S10B (C5329585, 3.29 USD): 1.77 in 160 x 128 ST7735S module | cheaper, but lower resolution, TN viewing angles, other driver |
| HS24S010B / HS280S010B (2.4 / 2.8 in modules) | too large for the 95 x 95 PCB; little stock |
| Generic 2.0 in ST7789 module (AliExpress, about 2-4 USD) | not on LCSC; hole positions vary by seller. Fallback if the HS20S010B runs out (same pin order 1-8) |
| HS OLED modules with header (C7465997, C7465999) | small, monochrome, burn-in with a static BPM (as in ADR-009) |
| DFRobot / Waveshare modules on LCSC | 7-68 USD, no stock |

## Decision

HS20S010B on four M2.5 x 7 mm standoffs, soldered by hand on a 1 x 10 2.54 mm header (J8). BLK from GPIO24 drives
the module's own backlight transistor; Q1, R65-R67 are gone. Positions in
[ICD-2 section 5](../interfaces/ICD-2-brick-mechanics.md#5-control-brick-pcb-95-x-95), fit and height in
[analyses 7](../verification/analyses.md#7-display-module-fit-and-height).

## Consequences

- Works without a case; the lid needs only a window. No ZIF, tail fold or pin-order question.
- One Extended part fewer per control-brick order (3.07 USD), about 1.9 USD more per display.
- The backlight runs from +3V3 through the module's 10 ohm: about 30 mA instead of 42 mA, so dimmer (to judge on the
  bench, OI-30). It no longer loads the L78M05.
- The module (63.2 mm) is longer than the bare panel (51.8 mm); its left edge reaches into the MCU zone (header at
  x = 16.5).
- Stock is small (81): buy the prototype quantity with the first order.
