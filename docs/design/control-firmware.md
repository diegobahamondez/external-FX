# Control brick firmware: design description

| Doc | Firmware | Status | Date |
| --- | --- | --- | --- |
| DES-CTL-FW | `firmware/control-brick` 0.3 for schematic rev 0.8 | Draft: builds for the RP2350B, portable parts host-tested; not run on hardware | 19 Dec 2026 |

How the control brick's firmware meets CTL-001 to CTL-016, BUS-004 / BUS-005 and AUD-007 / AUD-008
(requirements). Hardware: control brick (pins in section 2, the schematic
is the master). Interfaces: [ICD-1](../interfaces/ICD-1-brick-connector.md) (bus lines),
[ICD-3](../interfaces/ICD-3-dsp-brick-i2c.md) (DSP bricks), PT2399 bricks. Code
and how to build it: `firmware/control-brick/README.md`.

## 1. Structure

| Core | Runs | Timing |
| --- | --- | --- |
| 1 | The master effect only: I2S DMA interrupt (32-frame blocks, 0.67 ms) -> input gate -> the DSP brick's engine with the master-effect table. Everything in RAM; the beat repeat's audio in the PSRAM | hard real time |
| 0, interrupt | Sampler, 2 kHz hardware alarm: BPM_ENV ADC every tick, LADDER / BTN on alternate ticks, one knob per tick (averages of 16, about 42 per second), encoder and the four buttons (with edge times) into rings | 500 us |
| 0, main loop | bypass relay and watchdog; USB VBUS and console; BPM detector -> tempo; ladder -> bus; inputs -> tempo / UI; bus poll (one I2C transaction per step); beat clock -> core 1; LEDs; display; settings | cooperative, no blocking waits |
| 0, interrupts | PWR_OK falling edge (relay off, power-fail save); USB (TinyUSB, the SDK's background task) | at once |

![Home screen](../../firmware/control-brick/test/ui_home.png)

*The home screen as drawn by the firmware's own code (`firmware/control-brick/test/ui_preview.py`).*

- **Fail-safe (AUD-007, AUD-008):** the dry passes RET -> FX OUT in analog. A codec that does not answer leaves
  the master effect off ("CODEC ERROR" on the display); no BCLK shows "NO AUDIO CLOCK"; everything else keeps
  working. The bypass relay K1 keeps the stack out of the path while starting, with no end cap, on a failing 12 V,
  after a crash (watchdog) and before a reset (section 9).
- **Flash writes:** settings are saved 3 s after the last change, from core 0 with its interrupts off (a page
  program, about 1 ms; once in 16 saves also a sector erase, about 50 ms, when the sampler loses those samples and
  the BPM detector tolerates it). Core 1 keeps playing: `tools/check_ram.py`
  follows the audio interrupt's call graph in the built ELF and fails the build if any function on it is in flash.
  The PSRAM shares the QSPI bus with the flash, so a write also takes it away: the save waits while the beat repeat
  is using it, core 1 is held off it during the write (`bigmem_hold`, acknowledged at the next block), and the
  PSRAM's QMI configuration is written back afterwards (the boot ROM's flash routines reset its write format).
- **Memory (RP2350B, 520 kB):** 274 kB static plus about 6 kB for USB: 176 kB delay arena for the master effects
  (the DSP brick's figure), 61 kB for two display bands, 12 kB for the BPM detector. No frame buffer. Flash: 120 kB.
  **PSRAM** (8 MB, rev 0.8, `src/psram.c`): first 4 MB for the beat repeat (21.8 s of stereo), 4 MB spare.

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
| 3 | REPEAT (`fx/fx_repeat.c`): beat repeat from the next grid boundary (at most the next bar) | forward, reverse | tone, decay per pass, time (free, 30 ms-4 s) | slice: 1/32 .. 1/2, 1 / 2 / 4 BAR | PSRAM 4 MB (without PSRAM: 173 kB, 0.9 s) |
| 4 | REVERB (the DSP brick's) | plate, hall | tone, decay, pre-delay (free) | pre-delay | 105-130 kB |

- **Engage** (FX ON) opens a 5 ms input gate in front of the effect; disengage closes it, so echo and
  reverb tails ring out (echo-out) and the repeat fades in 5 ms.
- **Panel knobs** (CTL-014, ADR-015): LEVEL -> knob 1, FEEDBACK /
  DECAY -> knob 3 (feedback, decay, resonance), TONE -> knob 2 (tone, centre). The knobs are the truth: their
  positions are copied into the selected effect whenever it changes, so switching effects keeps what the panel
  shows; read again at power-up, not saved. Knob 4 (free time, depth, pre-delay) stays in the menu. Filtering
  (`logic/input.c`): averages of 16 ADC samples, smoothing (about 0.07 s), 0.75 % hysteresis, 1 % end zones;
  host test: no change at rest with noise, 0 and 100 reached, a jump settles in about 0.2 s.
- The wet is always **added** to the analog dry (ADR-005): the filter is a moving resonant peak, the repeat a
  stutter over the music. Removing the dry is not possible in this circuit.
- **Beat clock to core 1** (`fx/transport.c`): core 0 converts the tempo's beat time to an audio frame index (the
  codec and the timer share the 12 MHz crystal) and publishes it through a seqlock every 5 ms. The anchor is the
  start of the current **4-bar phrase** (beat count a multiple of 16), so grids of up to 16 beats keep their phase;
  bars count from beat 0 of the tempo, which TAP sets to the first tap of a sequence. (Firmware 0.1 published the
  latest beat: a grid longer than a beat restarted every beat, so a synced repeat at 1/2, 1/4. or 1/2T never
  started and filter sweeps longer than a beat jumped back each beat.) The effects detect a grid boundary as a wrap
  of the grid position, so a frame of anchor jitter neither skips a boundary nor makes a false one.
- **Beat repeat in the PSRAM** (`fx/fx_repeat.c`, `fx/bigmem.c`): engaged, it waits for the next point of its
  grid (the slice, or the bar for slices longer than a bar), records one slice (the dry plays it meanwhile) and
  loops it until disengaged, each pass DECAY down. Slices: the division at the tempo up to 4 bars (7.7 s at
  124 BPM), halved if longer than 20 s; FREE 30 ms-4 s. One 32-bit word per stereo frame through the uncached
  window (0x15000000): one QSPI transaction per frame, about 0.3-0.4 us at 75 MHz, about 2 % of core 1 (estimate, OI-38); the XIP
  cache stays with core 0's code. Without PSRAM (not fitted, wrong ID or failed boot test) the repeat uses the SRAM
  arena as in 0.1: 0.9 s, longer divisions halved.
- **Load:** ECHO and REVERB are the emulated code (hall 41-55 % of one core, analyses 6); the filter (per-sample
  float SVF) and the repeat are lighter than the echo. To measure on the board (OI-18).

## 5. User interface (CTL-006, CTL-007, CTL-008, CTL-013)

| Control | Home screen | Menu |
| --- | --- | --- |
| Knobs LEVEL / FEEDBACK-DECAY / TONE | master effect, live (pop-up with the value) | same |
| Encoder turn | master beat division (filter: sweep; repeat: slice, up to 4 BAR; FREE at the bottom) | move / change |
| Push + turn | master effect: OFF, ECHO, FILTER, REPEAT, REVERB | - |
| TAP held + turn | tempo nudge | - |
| FX ON | master effect on / off, its LED shows it (CTL-015) | same |
| Click | shows the master effect and whether it is on (FX ON switches it) | enter, edit, confirm |
| Hold 0.6 s | menu | back (20 s idle closes) |
| TAP | tap tempo (AUTO off) | same |
| SYNC / AUTO | toggle (pop-up) | same |

| LED | Meaning |
| --- | --- |
| BEAT | 12 % of every beat |
| SYNC | sync on (SYNC_OFF low) |
| AUTO | on: locked; blinking 2 Hz: searching or holding; off: AUTO off |
| FX ON | the master effect is engaged |

Display (`src/ui.c`, ST7789 landscape, 37.5 MHz SPI with DMA): status bar, BPM (0.1 BPM, hysteresis against
flicker), master effect, the stack. Each region is redrawn only when its content changes. "NO END CAP" appears in
the status bar and over the stack within about 0.1 s of LADDER floating (CTL-007); "POWER LOW" (PWR_OK) and
"FAULT: BYPASS" (crash lockout) take precedence in the status bar.

Menus: **Master effect** (effect, variant, division, knob 4; the panel knobs' values shown), **Bricks** (per position: DSP effect /
variant / division written over I2C; PT2399 division and measured delay; rescan), **Tempo** (tempo, detect
range, AUTO, SYNC), **Display** (brightness, rotate 180), **Info** (firmware, codec, core 1 load, relay state,
12 V and watchdog resets, USB, PSRAM size and "in use", overruns, ladder and BTN readings, I2C errors, detector).

![Menus](../../firmware/control-brick/test/ui_menu_master.png)
![Encoder turn on the home screen](../../firmware/control-brick/test/ui_division.png)

## 6. Settings

Master effect and its settings per effect, tempo set by the user, AUTO, SYNC, detect range, PT2399 divisions per
type, brightness, rotation. Defaults: ECHO at 1/4 dotted (not engaged), AUTO and SYNC on, 78-155.

**Store (firmware 0.3, `src/settings.c`):** the last two flash sectors as 32 page-sized records, each with a
sequence number and CRC; loading takes the valid record with the highest sequence. A save programs the next erased
page; when none is left after a save, the sector without the newest record is erased right then, so an erased
page is always waiting. The power-fail save (PWR_OK) is therefore one page program and never an erase (a sector
erase is 45 ms typical, 400 ms max for the W25Q128JV, longer than the rails are likely to last), and a write cut
short leaves a bad CRC with the previous record still valid. Each sector is erased once every 16 saves. Firmware
0.1 / 0.2's single record (start of the last sector) is read once if nothing newer exists. Saves wait while the
beat repeat uses the PSRAM and while the 12 V is failing.

## 7. Verification

| Check | How | Result (19 Dec 2026, firmware 0.3) |
| --- | --- | --- |
| Builds for the RP2350B | `firmware/control-brick/build.ps1` (Arm GNU 14.2, SDK 2.1.1, TinyUSB) | 0 warnings, `control_brick.uf2` (120 kB) |
| Core 1 in RAM | `tools/check_ram.py` on the ELF | 17 functions, all in RAM |
| Ladder, encoder, knobs, tap, nudge, PT servo, BPM, master effects | `test/run_tests.py` | all pass |
| Bypass relay decision (`logic/bypass.c`) | `test/run_tests.py`, `bypass` | (26 Dec 2026) closes 4 s after PWR_OK goes high (power-up; 6 s when PWR_OK rises at 2 s); no end cap releases at once and re-arms after 1 s; PWR_OK low releases at once and re-arms 4 s after it returns; a PWR_OK glitch restarts the 4 s; forced off before a reset; crash lockout never closes |
| Settings store on a simulated NOR flash (`test/settings_test.c`) | `test/run_tests.py`, `settings_store` | the newest of 100 saves + 100 power-fail saves always loads; power-fail saves never erase; a program cut after 40 bytes keeps the previous record; 0.2 record migrated; garbage flash gives the defaults. 11 erases for 207 records |
| Beat repeat in the PSRAM (8 MB array on the host, the transport published as core 0 does with +-1 frame of anchor jitter) | `test/run_tests.py`, `repeat_psram` | 1/2, 1 BAR, 4 BAR start within 2 frames of their grid point and loop with correlation 0.992; no SRAM used; a flash hold silences it and it resumes; not busy after it stops. Without PSRAM: SRAM fallback. With the 0.1 anchor the same test fails (1 and 4 BAR never start) |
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
| Bars count from beat 0 of the tempo. Under AUTO the detector finds the beat, not the downbeat, so a 1-4 BAR repeat can start on any beat of the bar until TAP sets the "one" | tap the "one" (first tap of a sequence); downbeat detection later if it matters in use |
| The repeat records from the grid point on: the first loop pass comes one slice later (a bar for 1 BAR). A continuous capture into the PSRAM could loop the slice just played at once | try the current behaviour on the panel first (OI-38) |
| PSRAM timing (75 MHz, RX delay 1/2 clock) and the boot test only checked on paper | test plan 3.12 (OI-38) |
| The power-fail save needs +3V3 to last about 3 ms after PWR_OK falls (10.0 V). Estimate (schematic review, 19 Dec 2026): only 0.2 ms (control brick alone) to 0.5 ms (5 bricks) before the L78M05 drops out, so the save usually will not finish; the previous record survives and the 3 s save after each change keeps at most the last 3 s of changes at risk | measure at bring-up: PWR_OK falling to +3V3 at 2.7 V (the flash's minimum) with a full stack (test plan 3.13, OI-37) |
| USB uses Raspberry Pi's SDK CDC VID / PID | fine for a prototype; own PID (e.g. from pid.codes) before USB MIDI / audio |

## 9. Rev 0.8 hardware (firmware 0.3)

Schematic rev 0.8 (ADR-017, hardware in
control brick 2a / 6a); `src/board.h` has the rev 0.8 pin map.

| Pin / part | Firmware |
| --- | --- |
| GPIO23 RELAY_EN (bypass relay K1) | `logic/bypass.c` decides, `src/power.c` drives. Low from the first line of `main`. High once start-up is done (codec, audio core, first stack scan), with an end cap and PWR_OK high, all held for 1 s, and PWR_OK high for at least 4 s (`BYPASS_SETTLE_MS`: VBIAS and the output capacitors C40 / C42 settled through R50 / R60, no thump into the mixer; counted from PWR_OK, so a 12 V sag that does not reset the chip waits too). Low at once with no end cap, PWR_OK low, crash lockout, or before a reset the firmware starts (console `reboot` / `bootsel`: K1 off, settings saved, 20 ms for K1 to drop). A reset by the SDK's USB reset interface, the BOOT button or the watchdog floats GPIO23 and R84 drops K1 |
| GPIO47 PWR_OK (U10B) | Falling-edge interrupt: RELAY_EN low (U10A already pulls the gate low), pending settings written at once into the erased page kept ready (one page program: 0.7 ms typical, 3 ms max, no erase; section 6). While low and for 1 s after it returns: no other flash write, "POWER LOW" in the status bar, K1 off |
| Watchdog | 2 s, fed by the main loop, the stack scan and the effect fade wait. A hang resets the chip: K1 drops. Three watchdog resets in a row (count in watchdog scratch 0, kept through the reset, cleared at power-on and after 60 s of normal running) keep K1 released with "FAULT: BYPASS" on the display until power is cycled, so a crash loop cannot flap the relay |
| GPIO34 FX ON (SW6), GPIO35 its LED (D6) | FX ON switches the master effect on / off (CTL-015); the LED shows it. The encoder click on the home screen no longer switches it; it shows the effect's state (CTL-008) |
| USB-C, GPIO39 VBUS_DET | `src/usb.c`: the SDK's USB stdio (TinyUSB on core 0). CDC console mirroring the UART log, commands `status`, `save`, `reboot`, `bootsel`. The SDK's reset interface lets `picotool load -x ... -f` / `picotool reboot -u` (or opening the port at 1200 baud) restart into BOOTSEL: firmware updates over USB-C (CTL-012). Self-powered descriptor; the D+ pull-up only while VBUS_DET is high (debounced 20 ms; GPIO39's internal pull-down off, it would pull VBUS / 2 below VIH). Raspberry Pi's SDK CDC VID / PID (0x2E8A / 0x0009), product "FX control brick". Later: USB MIDI clock, USB audio |
| PSRAM (GPIO0 = XIP_CS1n) | done in 0.2 for the beat repeat (section 4). The echo stays at 0.9 s |
| GPIO1, 37, 38, 46 | free; 37 / 38 = UART1 RX / TX if a MIDI port is added later |

During a stack rescan (about 1-1.5 s, main loop blocked) K1 is not re-evaluated: pulling the end cap then
releases it when the scan ends; PWR_OK is an interrupt and is not delayed.
