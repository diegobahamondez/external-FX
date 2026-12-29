# Hardware

Schematics of the external-FX boards. Each board folder holds the schematic as PDF, the bill of materials as CSV and
the KiCad source.

| Folder | Board | Schematic rev |
| --- | --- | --- |
| [control-brick](control-brick/) | Control brick: RP2350B, ES8388 codec, display, bypass relay, USB-C | 0.8 |
| [dsp-brick](dsp-brick/) | DSP brick: RP2040 and ES8388 codec | 0.2 |
| [echo-v1](echo-v1/) | Echo v1: PT2399 echo on an Arduino UNO shield, delay set by an I2C DAC for tempo sync | v1 |
| [echo-v1-adapter](echo-v1-adapter/) | Adapter from the control brick's connector to the echo v1 | 0.1 |
| [lib](lib/) | Symbols shared by all boards (`fx-parts.kicad_sym`) | |

## Opening the KiCad files

Use KiCad 10 or later and open the `.kicad_pro` file in a board folder. The shared symbols in `lib` are found
automatically. Footprints and PCB layouts are not included: the footprint names in the schematics and BOMs refer to
a private library.

## Bill of materials

Columns: Refs, Qty, Value, Manufacturer, MPN, LCSC (part number at LCSC / JLCPCB), Footprint, Notes. Parts that are
not fitted are left out.

## Conventions

- **A GND** is the audio ground, **D GND** the power and logic ground. They join once on every board, at a net tie.
- How the boards connect to each other: [ICD-1 brick connector](../docs/interfaces/ICD-1-brick-connector.md) and
  [ICD-2 brick mechanics](../docs/interfaces/ICD-2-brick-mechanics.md).
