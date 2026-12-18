# System architecture

| Doc | Revision | Status | Date |
| --- | --- | --- | --- |
| ARCH | 1.0 | Agreed | 18 Dec 2026 |

How the boards share the work. Details live in the interface documents (`interfaces/`) and the board designs
(`design/`); terms in the [glossary](glossary.md).

## 1. Block diagram

```
 Xone:43                CONTROL BRICK                       EFFECT BRICKS (0-5)            END CAP
 X:FX SEND ──RCA──> FX IN ──┬───────── CHAIN ──> [brick 1] ──> [brick 2] ──> ... ──> CHAIN ─┐
                            └─> BPM detector                                               │
 X:FX RETURN <─RCA── FX OUT <── master effect <── RET <───────── (passed unchanged) <── RET ─┘

 12 V DC ──> diode ──> VIN ───────────────────────> VIN ─────────> VIN
             RP2350B: display, encoder, TAP / SYNC / AUTO, bus master (I2C, SEL1-5, SYNC_OFF, CLK_COUNT, LADDER / BTN)
```

## 2. Partitioning

| Function | Where |
| --- | --- |
| Mixer connection, power input | control brick only |
| Tempo: detection, tap, display, distribution | control brick |
| Effects, their knobs and DIV buttons | each effect brick |
| Master effect (last in the chain) | control brick |
| Position and brick count | SEL lines and ladder, read by the control brick; closed by the end cap |
| 5 V / 3.3 V | every brick from VIN |

## 3. Audio

- Line level about 0 dBu, AC coupled, stereo, unbalanced. Mixer send -> FX IN -> CHAIN -> each effect -> end cap ->
  RET (straight back through every brick) -> master effect -> FX OUT -> mixer return.
- Every effect brick: input 18 k, output 470 ohm, analog dry path at unity gain with the wet summed in:
  out = in - wet ([ADR-005](decisions/ADR-005-analog-dry-path.md)). The dry has no delay, so it adds correctly to the
  mixer's own dry ([ICD-4](interfaces/ICD-4-mixer.md)).
- Headroom: stages clip at about +10.8 dBu; codecs reach full scale at about +10 dBu.
- With no effect brick the audio passes straight through. With no end cap the loop is open and FX OUT is silent.

## 4. Power

| Rail | Source | Users |
| --- | --- | --- |
| VIN 12 V | control brick DC jack -> Schottky | every brick, NE5532s, L78M05s |
| +5V | each brick's L78M05 | its logic; on the control brick also the bus pull-ups and +5V_REF (50 mA) |
| +3V3 | each brick's AMS1117-3.3 | MCU, flash, codec, display |
| +1V1 | each MCU's core regulator | RP2040 / RP2350B core |

A standalone-built brick can feed VIN from its own DC jack (diode-OR). Budget in
[analyses 5](verification/analyses.md#5-power).

## 5. Grounds

A GND (audio) and D GND (power and logic) run on separate connector pins and join once in every brick, at a net tie
near its codec or clock logic ([ADR-006](decisions/ADR-006-grounds.md)).

## 6. Control and tempo

- **Detection:** the control brick listens to FX IN (before any effect) through a 120 Hz low-pass into its ADC; the
  RP2350B finds the beats in firmware. TAP overrides; TAP held + encoder nudges; AUTO switches detection off.
- **Distribution:** DSP bricks get the tempo and divisions over I2C ([ICD-3](interfaces/ICD-3-dsp-brick-i2c.md)).
  PT2399 bricks get a delay set through their I2C DAC and measured on CLK_COUNT. SYNC_OFF (the SYNC button) lets every
  brick run free from its own knobs.
- **Brick input:** DIV buttons of PT2399 bricks on the BTN ladder; DSP bricks report theirs over I2C.

## 7. Discovery

At start the control brick reads LADDER (brick count, end cap present), then releases the SEL lines one at a time:
the DSP brick at that position answers at 0x30 and takes 0x30 + position. PT2399 bricks are found by their fixed
DAC addresses. Positions need no jumpers ([ADR-004](decisions/ADR-004-position-sel-and-ladder.md)).

## 8. Firmware

| Board | Processor | Structure | Code |
| --- | --- | --- | --- |
| Control brick | RP2350B | core 0: display, BPM, controls, bus; core 1: master effect | to write (prototype on a Pico 2) |
| DSP brick | RP2040 at 200 MHz | core 1: audio only (PIO I2S, DMA, effect); core 0: knobs, buttons, LED, I2C, settings | `firmware/dsp-brick` |

Both are programmed by SWD only, from a rear-wall slot, with a Raspberry Pi Pico as probe.

## 9. Behaviour when something is missing

| Condition | Behaviour |
| --- | --- |
| No control brick (standalone brick) | runs from its own knobs, free tempo |
| No end cap | LADDER high, FX OUT silent, display "no end cap" |
| No effect bricks | audio passes through; BPM meter / tap tempo with master effect |
| Firmware or codec failure | dry passes at unity |
| Nothing sent by the mixer | tempo held, relocks within a few beats |
| Control brick booting | SEL lines high briefly (harmless) |
