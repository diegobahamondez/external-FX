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
- Mean Well RD-35A — already bought, BUT outputs +5V/4A and +12V/1.5A (both positive, no negative rail) — unusable as-is for analog section
- Replacement needed: triple-output PSU with +5V, +12V/+15V, −12V/−15V
  - Candidate: Mean Well RT-65B (+5V/5A, +12V/2.8A, −12V/1A) — ±12V sufficient for all ICs
  - Candidate: Mean Well RT-65C (+5V/5A, +15V/2.2A, −15V/0.5A)
- ±12V (or ±15V) for analog signal path, +5V for MCU/display/PT2399/BTDR-2H
- L7805CV not needed — +5V comes directly from PSU
- No bridge rectifier or linear regs needed

## Power rail current budget
- +12V or +15V: ~35mA actual, ~55mA with margin (INA217, DRV134, TL072×6, TL071×3, LM393, V2164D)
- −12V or −15V: ~35mA actual, ~55mA with margin (same ICs, symmetric draw)
- +5V: ~125mA actual, ~190mA with margin (PT2399×2, ATmega328P, TM1637+display, BTDR-2H)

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
- All pots: Bourns PTV09A 9mm D-shaft (lin), Alpha RV09 9mm D-shaft (log from Banzai Music)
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
- ALL parts ordered — Amazon (arriving tomorrow), Mouser, Banzai Music
- KiCad 10 installed
- Next step: schematic design, block 1 — power supply

## Files in this folder
- master_bom.csv — SOURCE OF TRUTH: all final PCB components with part numbers and order status
