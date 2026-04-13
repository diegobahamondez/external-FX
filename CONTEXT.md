# DJ FX Unit — Project Context

## What this is
Custom analog FX device for Allen Heath Xone:43 mixer (Send/Return loop).
Full analog signal path, Pioneer-style effects.

## Effects (in signal chain order)
1. Echo — PT2399 #1, BPM-synced, 1/4–1/2–3/4 division switch, feedback, hi-cut, wet level, bypass
2. Delay — PT2399 #2, same controls as echo, different feedback topology
3. Reverb — Belton BTDR-2H Medium, size/decay, damp, pre-delay, wet level, bypass
4. Gate — V2164D VCA + LM393 comparator, BPM-synced chop, threshold, attack, release, hold, bypass
5. Global dry/wet blend knob

## BPM engine
- ATmega328P-PU DIP-28 MCU (breadboard, programmed via Mega as ISP)
- Auto-detect (envelope follower + LM393) / manual tap tempo toggle
- TM1637 4-digit 7-seg display
- 3x tactile buttons (one per effect) cycle note division 1/4 → 1/2 → 3/4
- Display shows BPM normally, briefly shows division on button press
- Outputs BPM-derived clock to Echo, Delay, Gate circuits

## I/O
- Balanced TRS input: INA217AIP (DIP-8)
- Balanced TRS output: DRV134PA (DIP-8)
- Unbalanced signal path internally

## Power supply
- Mean Well RD-35A switching PSU → ±15V regulated (1.2A per rail)
- +5V: L7805CV fed from +15V rail (~1W drop, 1x heatsink)
- ±15V for analog signal path, +5V for MCU/display/PT2399

## Key ICs
- TL072CP — dual op-amp (signal path, filters)
- TL071CP — single op-amp (output buffers)
- LM393N — dual comparator (BPM envelope detect + gate trigger)
- INA217AIP — balanced input receiver
- DRV134PA — balanced output driver
- PT2399 x2 — echo + delay
- BTDR-2H Medium — reverb brick
- V2164D — quad VCA (gate chopper + per-effect wet levels)
- ATmega328P-PU — BPM engine MCU (DIP-28, breadboard, ISP via Mega)
- TM1637 — 4-digit display driver

## Build approach
- Prototyping on breadboard block by block
- Each block: SVG schematic first → breadboard test → KiCad 8 schematic file
- Block order: power supply → input stage → BPM engine → echo → delay → reverb → gate → output mixer → balanced I/O

## Status
- Amazon items 1-7 ordered (Mega, ATtiny85 spare, TM1637, breadboards, jumpers, multimeter)
- Musikding order pending (PT2399 x4, V2164D, BTDR-2H Medium)
- Mouser order pending (see mouser_full_build.csv)
- Mean Well RD-35A to be added to Amazon order
- Next step: power supply schematic (block 1 of 9)
- KiCad 8 not yet installed

## Files in this folder
- master_bom.csv — SOURCE OF TRUTH: all final PCB components, sourcing status per row
- mouser_full_build.csv — Mouser-only BOM (confirmed PNs, import via BOM tool)
- sourcing_manual.txt — parts with no confirmed PN yet: search by spec
- farnell_digikey.txt — INA217AIP + DRV134PA: unavailable on Mouser
- musikding_order.txt — PT2399 x4, V2164D, BTDR-2H Medium
- amazon_phase2.txt — power supply + MCU + breadboard hardware (all bought)