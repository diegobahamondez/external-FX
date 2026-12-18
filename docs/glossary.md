# Glossary

| Term | Meaning |
| --- | --- |
| A GND / GNDA | Audio ground: audio returns, op-amps, codec analog, VBIAS. Connector pins 2, 4, 6, 8 |
| ADR | Architecture decision record: one page per decision with its context, options and consequences (`decisions/`) |
| Basic / Preferred / Extended | JLCPCB part classes. Basic and Preferred Extended load free; Extended costs 3.07 USD per part per order |
| Brick | A module in a printed body that plugs into its neighbours. Effect brick, control brick, end cap |
| BTN | Bus line on which PT2399 bricks' DIV buttons tap the ladder; read by the control brick's ADC |
| CHAIN | Audio going left to right through the effects (connector pins 1, 3) |
| CLK_COUNT | Shared open-drain line on which the control brick counts a PT2399 brick's clock |
| CLK_OFF | A PT2399 brick's own SEL1 used to hold its clock divider in reset |
| D GND / GND | Power and logic ground. Connector pins 9, 10, 13, 16 |
| DIV- / DIV+ | Two buttons per effect brick; note division of the effect's time |
| Division | Musical length of a delay time relative to the beat (1/8, dotted, triplet, ...) |
| DNP | Do not populate: footprint on the PCB, part not fitted in the default build |
| Dry / wet | The unprocessed signal / the effect's added signal |
| DSP brick | The reprogrammable effect brick (RP2040 + ES8388); the reverb is its first firmware |
| Economic PCBA | JLCPCB's low-cost assembly service (top side, limited options) |
| End cap | The right end of a stack: joins CHAIN to RET and LADDER to ground |
| FX IN / FX OUT | The control brick's RCA jacks to the mixer's X:FX send / return |
| ICD | Interface control document: the contract between boards (`interfaces/`) |
| LADDER | Bus line through two equal resistors per brick, giving the brick count |
| Master effect | The control brick's own effect between RET and FX OUT |
| NT1 | The net tie joining A GND and D GND on a board |
| OI | Open item ([open items](open-items.md)) |
| PCB coordinates | mm from the PCB's front-left corner, x right, y to the rear ([ICD-2](interfaces/ICD-2-brick-mechanics.md)) |
| RET | Audio returning right to left, untouched, from the end cap to the control brick (pins 5, 7) |
| SEL1-SEL5 | Select lines that shift by one pin per brick: position without jumpers |
| Stack | Control brick + effect bricks + end cap |
| Standalone build | An effect board fitted with its own jacks and DC jack instead of the brick connectors |
| SYNC_OFF | Common line: high = bricks run free from their knobs, low = the control brick sets the tempo |
| VBIAS | Mid-supply reference (12 V / 2) for the single-supply op-amps |
| VIN | 12 V on connector pins 11, 12 |
| X:FX | The Xone:43's external effects send / return loop |
