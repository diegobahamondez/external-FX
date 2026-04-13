# DJ FX Unit — Project Context

## What this is
Custom analog FX device for Allen Heath Xone:43 mixer (Send/Return loop).
Full analog signal path, Pioneer-style effects.

## Effects (in signal chain order)
1. Echo — PT2399 #1, BPM-synced, 1/4–1/2–3/4 division switch, feedback, hi-cut, wet level, bypass
2. Delay — PT2399 #2, same controls as echo, different feedback topology
3. Reverb — Belton BTDR-2H Medium, damp, pre-delay, wet level, bypass (decay is fixed in brick)
4. Gate — V2164D VCA + LM393 comparator, BPM-synced chop, threshold, attack, release, hold, bypass
5. Global dry/wet blend knob

## BPM engine
- ATmega328P-PU DIP-28 MCU (breadboard, programmed via Mega as ISP)
- Auto-detect (envelope follower + LM393) / manual tap tempo toggle
- TM1637 4-digit 7-seg display (already bought)
- 3x tactile buttons (one per effect) cycle note division 1/4 → 1/2 → 3/4
- Display shows BPM normally, briefly shows division on button press
- Outputs BPM-derived clock to Echo, Delay, Gate circuits

## I/O
- Balanced TRS input: INA217AIP (DIP-8)
- Balanced TRS output: DRV134PA (DIP-8)
- Unbalanced signal path internally

## Power supply
- Mean Well RD-35A switching PSU → ±15V regulated (1.2A per rail) — already bought
- +5V: L7805CV fed from +15V rail (~1W drop, 1x heatsink)
- ±15V for analog signal path, +5V for MCU/display/PT2399
- No bridge rectifier or linear ±15V regs needed

## Key ICs
- TL072CP — dual op-amp (signal path, filters)
- TL071CP — single op-amp (output buffers)
- LM393P — dual comparator (BPM envelope detect + gate trigger)
- INA217AIP — balanced input receiver
- DRV134PA — balanced output driver
- PT2399 x2 — echo + delay
- BTDR-2H Medium — reverb brick
- V2164D — quad VCA (gate chopper + per-effect wet levels)
- ATmega328P-PU — BPM engine MCU (DIP-28, breadboard, ISP via Mega)
- TM1637 — 4-digit display driver

## Controls (per effect)
- Echo: time (50k lin), feedback (100k lin), hi-cut (100k lin), wet (100k log)
- Delay: same as echo
- Reverb: pre-delay (100k lin), damp (100k lin), wet (100k log)
- Gate: threshold (10k lin), attack (100k lin), release (100k lin), hold (100k lin), wet (100k log)
- Global: dry/wet (100k log)
- BPM: envelope sensitivity (100k lin)
- All pots: Bourns PTV09A 9mm D-shaft (lin), Alpha RV09 9mm D-shaft (log from Musikding)
- All bypass switches: SPDT slide EG1218 (breadboard), final build TBD
- Note division: Omron B3F-1000 tactile buttons x3 (one per effect)

## Build approach
- Prototyping on breadboard block by block
- Each block: SVG schematic first → breadboard test → KiCad 10 schematic file
- Block order: power supply → input stage → BPM engine → echo → delay → reverb → gate → output mixer → balanced I/O
- IC sockets used throughout (machined pin, Mill-Max 110-41-3xx series)

## Programmer setup
- Elegoo Mega + ArduinoISP sketch → ISP programmer for ATmega328P-PU
- Wiring: Mega 51→MOSI, 50→MISO, 52→SCK, 53→RESET of ATmega328P
- 10uF cap between Mega RESET and GND before programming
- Burn bootloader first on bare ATmega328P-PU chip before uploading sketches

## Status
- ALL Amazon items bought (Mega, ATtiny85 spare, TM1637, breadboards, jumpers, multimeter, Mean Well RD-35A)
- Musikding order pending (PT2399 x4, V2164D, BTDR-2H Medium, 6x 100k log pot)
- Mouser order finalised and ready to place (see mouser_full_build.csv)
- INA217AIP + DRV134PA: source from Farnell or Digi-Key (see farnell_digikey.txt)
- KiCad 10 installed, starting schematic design
- Next step: schematic design, block 1 — power supply

## Files in this folder
- master_bom.csv — SOURCE OF TRUTH: all final PCB components with confirmed part numbers
- mouser_full_build.csv — Mouser-only BOM (confirmed PNs, ready to import via BOM tool)
- sourcing_manual.txt — parts searched manually by spec (now mostly resolved)
- farnell_digikey.txt — INA217AIP + DRV134PA: unavailable on Mouser
- musikding_order.txt — PT2399 x4, V2164D, BTDR-2H Medium, 6x 100k log pot
- amazon_phase2.txt — all items bought

## Web search notes (for future reference)
- Mouser product pages and search URLs consistently time out via WebFetch
- DuckDuckGo (html.duckduckgo.com/html/?q=...) reliably returns results
- Use DuckDuckGo for part number lookups, then verify on distributor site manually
