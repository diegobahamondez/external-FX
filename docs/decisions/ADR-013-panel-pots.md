# ADR-013: Panel pots: CTR 9 mm linear, Bourns PTV09A-4 log

| Status | Date |
| --- | --- |
| Accepted | 16 Dec 2026 |

## Context

Up to 4 pots per brick; cost matters. The echo v1 used Bourns PTV09A pots everywhere.

## Options considered

| Taper | Part | Price (10+, Dec 2026) |
| --- | --- | --- |
| Linear (B) | CTR R09022N0-FB20B7.0 series, 9 mm, shaft perpendicular, 20 mm flatted. 50 k = `-B503-000` (C18213417) | 0.36 USD |
| Log (A) | Bourns PTV09A-4020F-A104 (100 k), 20 mm flatted shaft (LCSC number to confirm) | 1.61 USD |

## Decision

CTR for every linear position, Bourns for the log positions (echo / delay BASS). Design new circuits around 50 k
linear wherever the value is free. No cheap log pot was found at LCSC.

## Consequences

- Naming trap: Bourns' "vertical / side mount" (PTV09A-2, -3) and Alps' "horizontal" (RK09K1110) are right-angle
  pots, not used. Bourns' -4 ("horizontal / rear mount") is the upright one.
- CTR footprint drawn in `kicad/lib/fx-parts.pretty` (16 Dec 2026), pin 1 = CCW end; check it against the shaft and
  bushing heights before the panel is drawn. Its bushing diameter is not on its drawing (OI-3).
- Stock was about 800 of the CTR 50 k across two LCSC numbers: check before each order.
- The echo v1 boards keep the Bourns pots they were ordered with.
