# ICD-3: DSP brick I2C protocol

| Doc | Revision | Status | Date |
| --- | --- | --- | --- |
| ICD-3 | 0.2 | **Proposed** (confirm with the control brick firmware, OI-15) | 18 Dec 2026 |

How the control brick (RP2350B, I2C master, 100 kHz, 5 V pull-ups, [ICD-1](ICD-1-brick-connector.md)) talks to a
DSP brick (RP2040, I2C slave behind BSS138 level shifters). Implementation on the DSP brick:
`firmware/dsp-brick/src/stack_i2c.c`. Moved here from `firmware/dsp-brick/PROTOCOL.md` on 18 Dec 2026; the
register map is unchanged.

## Rules

- A DSP brick works with no master at all (standalone): nothing here is required for it to make sound.
- Register access as on an EEPROM: write `[reg]` then data bytes, or write `[reg]` and read with a repeated
  start. The pointer auto-increments. 16-bit values are little-endian.
- Every DSP brick boots at **0x30** and keeps quiet on the bus until it is addressed through its own SEL1.

## Address assignment (at every control-brick start-up)

For position p = 1 to 5:

1. Probe 0x30 + p. If it answers with `ID = 0xD5` (register 0x00), a DSP brick already has that address from
   an earlier run (bricks keep their address until power-off): done with this position.
2. Raise SEL_p, wait 5 ms (the brick debounces SEL1 for 2 ms).
3. Probe 0x30. If it answers with `ID = 0xD5`, write register 0x2F = 0x30 + p.
4. Lower SEL_p, wait 5 ms, then talk to the brick at 0x30 + p.

A PT2399 brick at that position sees a CLK_OFF pulse of about 10 ms: harmless. A brick with SEL1 low and no
address never ACKs, so two DSP bricks never answer 0x30 together. A DSP brick needs about 100 ms after power-up
before it answers (codec start-up): retry the whole sequence for 1 s.

## Registers

| Reg | R/W | Meaning |
| --- | --- | --- |
| 0x00 | R | ID = 0xD5 (DSP brick) |
| 0x01 / 0x02 | R | firmware version major / minor |
| 0x03 | R | status: bit 0 codec OK, 1 audio running, 2 selecting an effect, 3 following a tempo, 4 address assigned |
| 0x04 | R | event counter: +1 at every event. Poll it at 10-20 Hz; when it changes, read 0x05 and 0x10-0x13 |
| 0x05 | R | last event: 1 DIV-, 2 DIV+, 3 variant changed, 4 effect select started, 5 select step, 6 effect confirmed |
| 0x06 | R/W | effect number, 1-based (1 reverb, 2 delay). Writing selects it, as the panel would (fade, saved) |
| 0x07 | R/W | variant, 0-based (reverb: 0 plate, 1 hall; delay: 0 stereo, 1 ping-pong) |
| 0x08 | R/W | division index (table below) |
| 0x09 | R | stack position 1-5, 0 = not assigned |
| 0x0A | R | audio core load, percent |
| 0x10-0x13 | R | 4 ASCII characters to show after an event: effect name, variant or division (`rEv`, `PLAt`, `1-8`) |
| 0x14-0x17 | R | 4 ASCII characters: current effect's short name |
| 0x18-0x1B | R | knob positions 0-255 (knob 1-4) |
| 0x20-0x21 | W | tempo x 10, 16-bit (1240 = 124.0 BPM); 0 = no tempo. Taken when 0x21 is written: write both in one transaction |
| 0x22 | W | 1 = follow the tempo (default), 0 = free: knob 4 sets the time (the control brick's SYNC button) |
| 0x2F | W | new address 0x31-0x35, accepted only while this brick's SEL1 is high and it has no address yet |

The text registers use characters a 7-segment display can show (`t` = triplet, `d` = dotted, `-` as the
fraction bar); chosen for the earlier 7-segment display, they show as they are on the IPS display. The control brick shows them for about 1 s after an event, and the effect name while selecting.

## Divisions

| Index | Text | Length (quarter notes) |
| --- | --- | --- |
| 0 | `FrEE` | knob 4 sets the time |
| 1 | `1-32` | 0.125 |
| 2 | `16t` | 0.167 |
| 3 | `1-16` | 0.25 |
| 4 | `8t` | 0.333 |
| 5 | `16d` | 0.375 |
| 6 | `1-8` | 0.5 |
| 7 | `4t` | 0.667 |
| 8 | `8d` | 0.75 |
| 9 | `1-4` | 1 |
| 10 | `2t` | 1.333 |
| 11 | `4d` | 1.5 |
| 12 | `1-2` | 2 |

A time longer than the effect's maximum (reverb pre-delay 0.6 s, delay 0.9 s) is halved until it fits.
Divisions other than FREE only act while a tempo is set and followed; otherwise knob 4 sets the time.

## Timing notes

- Saving a setting to flash pauses the brick's core 0 for about 50 ms, 3 s after the last change; an I2C
  transaction in that window is clock-stretched. The master's I2C timeout must be 100 ms or more.
- Changing effect or variant fades the wet out and in (about 0.15 s); the registers update when it is done.
