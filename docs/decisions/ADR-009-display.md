# ADR-009: 2.0 in colour IPS display

| Status | Date |
| --- | --- |
| Accepted; superseded by [ADR-014](ADR-014-display-module.md) on 18 Dec 2026 (same glass, as a module on its own PCB) | 17 Dec 2026 |

## Context

The display must show the BPM, the stack, divisions, effect names and menus.

## Options considered

| Option | Verdict |
| --- | --- |
| 0.56 in 7-segment (TM1637, FJ5461BH C38183, KiCad footprint CA56-12EWA) | too little for menus and effect names |
| HS 1.3 in SH1106 OLED (C7465997, about 4.8 USD) | small; OLEDs age with a static BPM shown for hours |
| HS 1.54 in SSD1309 OLED (C7465999, about 6.9 USD, 42.4 x 38 mm, `docs/reference/HS154L03W2C01_C7465999.pdf`) | same; SCL / SDA rated 3.3 V max |
| HS 2.42 in SSD1309 OLED (C7466001 / C7466000, about 13 USD, little stock) | expensive |
| **HS20HS072RX 2.0 in IPS 240 x 320, ST7789 SPI (C5329582, 3.51 USD)** | larger, cheaper, in stock (4263 on 17 Dec 2026) |

## Decision

HS20HS072RX on a 12-pin 0.5 mm FH34SRJ ZIF (J8), in a lid pocket, backlight PWM.

## Consequences

- Tail direction and J8 position worked out from the drawings (OI-19, confirm with a panel in hand).
- J8 is an Extended part.
