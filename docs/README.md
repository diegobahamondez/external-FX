# Documentation

| Question | Document |
| --- | --- |
| How do the boards share the work? | [system-architecture.md](system-architecture.md) |
| How do bricks connect electrically? | [ICD-1 brick connector](interfaces/ICD-1-brick-connector.md) |
| Brick size, connector and knob positions? | [ICD-2 brick mechanics](interfaces/ICD-2-brick-mechanics.md), drawing [brick-standard.png](brick-standard.png) |
| How does the control brick talk to a DSP brick? | [ICD-3 DSP brick I2C](interfaces/ICD-3-dsp-brick-i2c.md) |
| How does it connect to the mixer? | [ICD-4 mixer](interfaces/ICD-4-mixer.md) |
| How does the control brick's firmware work? | [design/control-firmware.md](design/control-firmware.md) |
| What does a term mean? | [glossary.md](glossary.md) |

## Building your own brick

A brick that follows ICD-1 (connector pinout, levels, grounds) and ICD-2 (PCB size, connector, knob and hole
positions) works in the stack. A DSP brick also answers the I2C protocol of ICD-3. Please share what you build in the
issues.

## Conventions

Dimensions in mm, PCB coordinates from the front-left corner of the board (ICD-2). Audio levels in dBu.
