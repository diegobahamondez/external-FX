# Control brick firmware: design description

| Doc | Firmware | Status | Date |
| --- | --- | --- | --- |
| DES-CTL-FW | `firmware/control-brick` 0.1 for schematic rev 0.6 | Draft: builds for the RP2350B, portable parts host-tested; not run on hardware | 18 Dec 2026 |

How the control brick's firmware meets CTL-001 to CTL-014, BUS-004 / BUS-005 and AUD-007
([requirements](../requirements.md)). Hardware: [control brick](control-brick.md) (pins in section 2, the schematic
is the master). Interfaces: [ICD-1](../interfaces/ICD-1-brick-connector.md) (bus lines),
[ICD-3](../interfaces/ICD-3-dsp-brick-i2c.md) (DSP bricks), [PT2399 bricks](pt2399-bricks.md#4-tempo-sync). Code
and how to build it: `firmware/control-brick/README.md`.

## 1. Structure

| Core | Runs | Timing |
| --- | --- | --- |
| 1 | The master effect only: I2S DMA interrupt (32-frame blocks, 0.67 ms) -> input gate -> the DSP brick's engine with the master-effect table. Everything in RAM | hard real time |
| 0, interrupt | Sampler, 2 kHz hardware alarm: BPM_ENV ADC every tick, LADDER / BTN on alternate ticks, one knob per tick (averages of 16, about 42 per second), encoder and the four buttons (with edge times) into rings | 500 us |
| 0, main loop | BPM detector -> tempo; ladder -> bus; inputs -> tempo / UI; bus poll (one I2C transaction per step); beat clock -> core 1; LEDs; display; settings | cooperative, no blocking waits |

![Home screen](../../firmware/control-brick/test/ui_home.png)

*The home screen as drawn by the firmware's own code (`firmware/control-brick/test/ui_preview.py`).*

- **Fail-safe (AUD-007):** the dry passes RET -> FX OUT in analog. A codec that does not answer leaves the
  master effect off ("CODEC ERROR" on the display); no BCLK shows "NO AUDIO CLOCK"; everything else keeps working.
- **Flash writes:** settings are saved 3 s after the last change, from core 0 with its interrupts off (about 50 ms;
  the sampler loses those samples, the BPM detector tolerates it). Core 1 keeps playing: `tools/check_ram.py`
  follows the audio interrupt's call graph in the built ELF and fails the build if any function on it is in flash.
- **Memory (RP2350B, 520 kB):** 274 kB static: 176 kB delay arena for the master effects (the DSP brick's
  figure), 61 kB for two display bands, 12 kB for the BPM detector. No frame buffer. Flash: 102 kB.

## 2. Tempo (CTL-001, CTL-002, CTL-004, CTL-005)

**Detector** (`logic/bpm_detect.c`), on the 120 Hz low-passed L + R from FX IN at 2 kHz:

1. DC removal, energy per 5 ms frame, log energy, its rise over 10 ms = onset strength (200 Hz). The log makes it
   independent of the level: no sensitivity setting.
2. Exponentially weighted autocorrelation of the onset strength, 840 lags (4.2 s, a bar at 58 BPM), time constant
   3 s, updated every frame (about 0.2 M multiply-adds per second).
3. Every 0.25 s each tempo of the range (0.5 BPM grid) scores the mean autocorrelation at 1 to 8 periods, plus a
   bonus for the 4-beat bar; the best is refined on the autocorrelation peaks (sub-frame interpolation) and its
   beat phase found with an 8-tooth comb over the onsets.
4. Locked when three successive estimates agree within 1 %. Below about -40 dBu for 1 s: no signal; it starts
   afresh when the music returns.

**One-octave range, chosen in the menu** (58-115, 78-155 default, 88-175, 98-195), as on DJ players: with the snare
filtered out, hip-hop at 88 and drum and bass at 176 are the same kick-and-bass rhythm, so the range decides the
octave. CTL-004's 80-180 BPM is covered by the ranges, not by one range (see section 8).

**Tempo and beat clock** (`logic/tempo.c`): one tempo and the time of one beat.

| Source | Behaviour |
| --- | --- |
| AUTO | follows the locked detector smoothly (time constant about 1 s, phase too); jumps when 3 results agree on a new tempo (8 at about twice or half: octave errors) |
| HOLD | AUTO on, no signal (mixer at Dry, a break): the last tempo and phase keep running (CTL-005) |
| TAP | 2 or more taps within 2 s of each other: a line fitted through up to 8 taps (finger jitter averages out); beat 1 = the first tap. **Tapping switches AUTO off** so detection cannot override it (CTL-002); AUTO switches it back on. A single tap after a pause only moves the beat to the tap |
| MANUAL | TAP held + encoder: nudge, 0.1 BPM per detent (1 BPM turned fast), phase kept continuous; also switches AUTO off. The TAP press that starts a nudge is undone (it does not move the beat or switch AUTO off by itself). The power-up tempo is the last one the user set |

The tempo is saved only when the user sets it (TAP, nudge), not while AUTO tracks it (flash wear).

**Host results** (`firmware/control-brick/test/run_tests.py`, synthetic music through a model of the BPM filter and
the 12-bit ADC):

| Music | Lock (beats from the start) | Mean error after lock | Beat clock error |
| --- | --- | --- | --- |
| 4/4 kick, 80-180 BPM, 0 / -10 / -20 dBu (10 cases) | 3.2-6.3 | 0.007-0.022 BPM | 0.1-1.7 ms |
| sparse techno, 132 | 5.3 | 0.027 | 0.3 ms |
| hip-hop 72, 88, 95 (swung kicks) | 3.8-3.9 | 0.006-0.008 | 0.8-1.1 ms |
| drum and bass 172, 174 (88-175 range) | 10 | 0.05-0.08 | 3-38 ms |
| 5 s of silence at 124 | held (HOLD); locked again 5.2 beats after the music returned | | |
| 124 -> 128 track change | followed in 4.8 s | | |

![BPM tracking on the synthetic test music](../../firmware/control-brick/test/bpm_tracking.png)

Synthetic music is a check of the method, not of the musical judgement: CTL-004 stays to be tested on real tracks
(test plan 3.10).

## 3. Bus master (BUS-004, BUS-005, CTL-003)

**Start-up discovery** (`src/bus.c`, about 1-1.5 s, again from the menu or when the ladder changes):

1. LADDER, 50 ms steady: 0-5 bricks, too many, or no end cap (`logic/ladder.c`, levels from the resistor values,
   ratiometric).
2. DSP bricks by ICD-3: for each position, probe 0x30 + p; else raise SEL_p, probe 0x30, write 0x2F; retried for
   1 s.
3. PT2399 bricks: SYNC_OFF low, each remaining position alone on CLK_COUNT (its SEL low, the others high) for
   10 ms: edges = a PT2399 brick. Each DAC that answers (0x62 echo, 0x63 delay) is stepped from code 400 to 3700;
   the position whose clock moves is that type.
4. Positions the ladder counts but nothing answers: "?".

**Running:** every SEL line low (ICD-1 6). Tempo x 10 and SYNC (0x20-0x22) go to each DSP brick when they change
and every 5 s; each DSP brick's event counter is polled at 20 Hz and an event shows the brick's 4-character text
for 1.2 s. SYNC_OFF follows the SYNC button.

**PT2399 delay servo** (`logic/pt_servo.c`): the target delay is the tempo x the brick type's division, halved into
the brick's measured range. While synced, one brick at a time is isolated on CLK_COUNT for a 20 ms gate (PWM6 B
counts the edges): delay = 683.21 ms / (16 x count / gate). Calibration at two codes gives the direction and range;
secant steps then reach 0.3 %, re-checked every second. Host test against a non-linear simulated brick, 70 cases:
worst 9 measurements (about 0.2 s), worst error 0.26 %. A PT2399 brick's DIV- / DIV+ on BTN steps its division
(stored per type in the control brick); the release slide of the 10 nF BTN filter gives no phantom presses (15 ms
settle, 30 ms idle before the next press).

Ladder margins in the host test, nominal: brick counts 206 ADC counts apart, buttons 277; with 1 % resistors and
+-8 counts of ADC error, 12 000 trials decode without error. Analyses 2 quotes 51 / 70 counts; to reconcile with
the measured readings at OI-6.

## 4. Master effect (CTL-009, CTL-010)

The DSP brick's engine (`firmware/dsp-brick/dsp/fx_engine.c`: fades, LEVEL law, wet polarity of the shared analog
stage) with the control brick's table (`fx/master_table.c`):

| # | Effect | Variants | Knobs 2 / 3 / 4 | Division | Arena |
| --- | --- | --- | --- | --- | --- |
| 1 | ECHO (the DSP brick's delay) | stereo, ping-pong | tone, feedback, time (free) | echo time | 173 kB |
| 2 | FILTER (`fx/fx_filter.c`): resonant band-pass swept with the beat, added on top | sine, rise | centre, resonance, depth | sweep = division x 8 beats (1/4 = 2 bars) | 0 |
| 3 | REPEAT (`fx/fx_repeat.c`): beat repeat from the next grid boundary | forward, reverse | tone, decay per pass, time (free) | slice | 173 kB |
| 4 | REVERB (the DSP brick's) | plate, hall | tone, decay, pre-delay (free) | pre-delay | 105-130 kB |

- **Engage** (encoder click) opens a 5 ms input gate in front of the effect; disengage closes it, so echo and
  reverb tails ring out (echo-out) and the repeat fades in 5 ms.
- **Panel knobs** (CTL-014, [ADR-015](../decisions/ADR-015-control-panel-knobs.md)): LEVEL -> knob 1, FEEDBACK /
  DECAY -> knob 3 (feedback, decay, resonance), TONE -> knob 2 (tone, centre). The knobs are the truth: their
  positions are copied into the selected effect whenever it changes, so switching effects keeps what the panel
  shows; read again at power-up, not saved. Knob 4 (free time, depth, pre-delay) stays in the menu. Filtering
  (`logic/input.c`): averages of 16 ADC samples, smoothing (about 0.07 s), 0.75 % hysteresis, 1 % end zones;
  host test: no change at rest with noise, 0 and 100 reached, a jump settles in about 0.2 s.
- The wet is always **added** to the analog dry (ADR-005): the filter is a moving resonant peak, the repeat a
  stutter over the music. Removing the dry is not possible in this circuit.
- **Beat clock to core 1** (`fx/transport.c`): core 0 converts the tempo's beat time to an audio frame index (the
  codec and the timer share the 12 MHz crystal) and publishes it through a seqlock every 5 ms.
- **Load:** ECHO and REVERB are the emulated code (hall 41-55 % of one core, analyses 6); the filter (per-sample
  float SVF) and the repeat are lighter than the echo. To measure on the board (OI-18).

## 5. User interface (CTL-006, CTL-007, CTL-008, CTL-013)

| Control | Home screen | Menu |
| --- | --- | --- |
| Knobs LEVEL / FEEDBACK-DECAY / TONE | master effect, live (pop-up with the value) | same |
| Encoder turn | master beat division (filter: sweep; repeat: slice; FREE at the bottom) | move / change |
| Push + turn | master effect: OFF, ECHO, FILTER, REPEAT, REVERB | - |
| TAP held + turn | tempo nudge | - |
| Click | master effect on / off | enter, edit, confirm |
| Hold 0.6 s | menu | back (20 s idle closes) |
| TAP | tap tempo (AUTO off) | same |
| SYNC / AUTO | toggle (pop-up) | same |

| LED | Meaning |
| --- | --- |
| BEAT | 12 % of every beat |
| SYNC | sync on (SYNC_OFF low) |
| AUTO | on: locked; blinking 2 Hz: searching or holding; off: AUTO off |

Display (`src/ui.c`, ST7789 landscape, 37.5 MHz SPI with DMA): status bar, BPM (0.1 BPM, hysteresis against
flicker), master effect, the stack. Each region is redrawn only when its content changes. "NO END CAP" appears in
the status bar and over the stack within about 0.1 s of LADDER floating (CTL-007).

Menus: **Master effect** (effect, variant, division, knob 4; the panel knobs' values shown), **Bricks** (per position: DSP effect /
variant / division written over I2C; PT2399 division and measured delay; rescan), **Tempo** (tempo, detect
range, AUTO, SYNC), **Display** (brightness, rotate 180), **Info** (firmware, codec, core 1 load, overruns,
ladder and BTN readings, I2C errors, detector).

![Menus](../../firmware/control-brick/test/ui_menu_master.png)
![Encoder turn on the home screen](../../firmware/control-brick/test/ui_division.png)

## 6. Settings

Last flash sector, CRC, versioned: master effect and its settings per effect, tempo set by the user, AUTO, SYNC,
detect range, PT2399 divisions per type, brightness, rotation. Defaults: ECHO at 1/4 dotted (not engaged), AUTO and
SYNC on, 78-155.

## 7. Verification

| Check | How | Result (18 Dec 2026) |
| --- | --- | --- |
| Builds for the RP2350B | `firmware/control-brick/build.ps1` (Arm GNU 14.2, SDK 2.1.1) | 0 warnings, `control_brick.uf2` |
| Core 1 in RAM | `tools/check_ram.py` on the ELF | 15 functions, all in RAM |
| Ladder, encoder, knobs, tap, nudge, PT servo, BPM, master effects | `test/run_tests.py` | all pass |
| Screens | `test/ui_preview.py` | `test/ui_*.png` |
| DSP brick and benchmark still build after the shared-code changes | their CMake builds | pass (the DSP brick's first Arm build) |

On hardware: test plan sections 1 and 3 (Pico 2 / RP2350B board first).

## 8. Open points

| Point | Proposal |
| --- | --- |
| CTL-004 says 80-180 BPM; one range cannot cover more than an octave without octave errors | reword: "80-180 BPM, in the selected one-octave detect range" (requirement is Proposed) |
| TAP and the nudge switch AUTO off | as designed for CTL-002; confirm on the panel with real use |
| ICD-3 has no effect count: the menu steps the DSP brick's effect number up to 16 and the brick ignores numbers it does not have | add register 0x0B = number of effects (ICD-3 0.3) |
| CLK_COUNT edges at the shortest PT2399 delays (1.4 MHz): R13 is 2.2 k (schematic rev 0.5 on) | OI-31: scope it with a PT2399 brick |
| PT2399 v2: the /16 divider and 683 ms x MHz come from the echo v1 | confirm in the PT2399 brick design |
| Panel: encoder direction (`ENC_REVERSE`), display MADCTL / colour order / inversion | bring-up (test plan 3.6) |
