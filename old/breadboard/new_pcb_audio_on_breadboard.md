# From the current breadboard to the new PCB's audio path

Bench steps to turn the breadboard into the audio path of the new echo PCB (`kicad\echo\echo.kicad_sch`, 13 Dec),
with parts from `old\ordered_components.csv` / `old\docs\master_bom.csv`. Written 14 Dec 2026.

## What is on the breadboard now

9 V supply, 7805, PT2399, one TL072. L and R summed through an RC network into TL072 pin 5. Echo-only output
(the simulation's "Breadboard, echo-only return"). No saved schematic shows exactly this: the closest is the
original echo shield (`kicad\echo\simulation\spice\echo_original_netlist.xml`, the simulation's "Original PCB"),
whose first TL072 (U3) does the sum on pin 5. Its BASS half (U3A) and its output amp (U6) are what is missing.

Target refs below are the new PCB's (E-xx). The same circuit with stock parts is drawn in
`old\breadboard\kicad\echo_controls_bb\echo_controls_bb.kicad_sch` (PT2399 block: there U8 = E-U3, U10 = E-U6).

Supply stays 9 V: bias 4.5 V instead of the PCB's 5.8 V, same circuit, less headroom (inputs clip at 1.5 V peak
instead of 2.8 V). Keep the Xone's send near 0 dBu.

## Block by block: check, keep or build

Mark each block: present and matching = keep; missing or different = build it as listed.

### 1. Bias (4.5 V)
E-R12 10k from +9 V, E-R13 10k to GND, E-C20 10 uF (+ at the midpoint) to GND. Probably there already.
Check: 4.5 V.

### 2. Stereo sum + buffer, E-U3B (TL072 pins 5, 6, 7): compare with yours

| Part | Value | From -> to |
| --- | --- | --- |
| E-R20 | 10k | IN_L (jack tip) -> SUM |
| E-R21 | 10k | IN_R (jack ring) -> SUM |
| E-R22 | 100k | SUM -> GND |
| E-C25 | 1 uF film | SUM -> pin 5 |
| E-R19 | 100k | pin 5 -> 4.5 V bias |
| wire | | pin 6 -> pin 7 |
| E-C24 | 10 uF, + at pin 7 | pin 7 -> ECHO_IN |
| E-R9 | 100k | ECHO_IN -> GND |

If your RC sum uses other values, change them to these: the levels in the simulation were calculated with them.
If your buffer has gain (resistors on pin 6) make it a plain follower.

### 3. BASS high-pass, E-U3A (pins 1, 2, 3 of the SAME TL072) - probably missing

| Part | Value | From -> to |
| --- | --- | --- |
| E-C30 | 100 nF film (MKS2) | ECHO_IN -> pin 3 |
| E-R26 | 1M (220k if you have none) | pin 3 -> 4.5 V bias |
| E-C31 | 10 uF, + at pin 3 | pin 3 -> E-R25 |
| E-R25 | 1k + 470 in series (= 1.5k) | -> BASS pot E-RV5 wiper and one end (tied) |
| E-RV5 | 100k log (Alpha) | other end -> GND |
| wire | | pin 2 -> pin 1 = HPF_OUT |

### 4. Into the PT2399
HPF_OUT -> E-C13 4.7 uF (+ at HPF_OUT, 4.5 V) -> E-R4 15k -> PT2399 input node (E-R2 10k to pin 16, E-R3 10k from
pin 15, E-C9 3.9 nF to GND, E-C10 4.7 uF + E-R10 10k to the FEEDBACK wiper).
If the PT2399 is fed straight from the buffer today (pin 7 / ECHO_IN), move that feed to HPF_OUT.
Check the 4.7 uF's direction: + towards the op-amp, the PT2399 node sits near 2.5 V.

### 5. PT2399 core, FEEDBACK, TIME - keep
Pin 2: 47 uF; pins 7, 8: 100 nF; 9-10 and 11-12: 100 nF; 15-16 and 13-14: 560 pF; pin 12 -> 10k -> node M
(15k from pin 14, 10k to pin 13, 4.7 nF to GND); pin 14 -> 5.6k -> 10 nF to GND and E-C14 10 uF -> **WET**.
FEEDBACK 50k: one end on WET, wiper -> E-R10, other end GND. TIME 50k: pin 6 -> 2k -> pot, wiper to GND.
Compare with yours; these are the values the PCB keeps.

### 6. Output - build (needs a second TL072, E-U6)
Remove the echo-only output (WET straight to the jack, or whatever buffer you used).

ECHO LVL pot E-RV4, 50k linear: one end on WET, other end on GND, wiper = **ECHO_LVL**
(clockwise towards WET = more echo).

Second TL072: pin 8 to +9 V, pin 4 to GND, 100 nF pin 8 to GND. Right = U6A (pins 1, 2, 3),
left = U6B (pins 7, 6, 5), refs in brackets:

| Part | Value | From -> to |
| --- | --- | --- |
| E-R27 (E-R29) | 100k | IN_R (IN_L) -> BLEND_R (BLEND_L) |
| E-R28 (E-R30) | 100k | ECHO_LVL -> BLEND_R (BLEND_L) |
| E-C21 (E-C32) | 1 uF film | BLEND -> pin 3 (pin 5) |
| E-R14 (E-R31) | 100k | pin 3 (pin 5) -> 4.5 V bias |
| E-R11 (E-R32) | 10k | pin 2 (pin 6) -> E-C22 (E-C33) |
| E-C22 (E-C33) | 10 uF, + towards the 10k | -> GND |
| E-R15 (E-R33) | 22k (PCB 21.5k) | pin 1 (pin 7) -> pin 2 (pin 6) |
| E-C39 (E-C40) | 22 pF (PCB 47 pF) | across the 22k |
| E-C23 (E-C34) | 10 uF, + at pin 1 (pin 7) | -> E-R17 (E-R16) |
| E-R17 (E-R16) | 470 | -> output jack ring (tip) |
| E-R34 (E-R18) | 100k | between the 10 uF and the 470 -> GND |

The dry for each output comes straight from its own input jack (E-R27 / E-R29), not from the mono buffer:
left and right stay separate. Each output = own input x1.07 + ECHO LVL x1.07.

## Parts (all in the two orders)
Block 3: 100 nF film, 1M or 220k, 10 uF, 1k, 470, 100k log pot.
Block 6: TL072, 50k lin pot, 8 x 100k, 2 x 10k, 2 x 22k, 2 x 470, 2 x 1 uF film, 4 x 10 uF, 2 x 22 pF, 100 nF.
Plus whatever block 2 needs to match (10k, 100k, 1 uF film, 10 uF).

## Order and checks

1. Block 3 + 4 first: the echo still comes out of your old output, BASS now thins it. DC: TL072 pins 1 and 7 at 4.5 V.
2. Block 6: DC: second TL072 pins 1 and 7 at 4.5 V, output jacks at 0 V.
3. With a track from the Xone send (about 0 dBu):
   - ECHO LVL at minimum: each output = its own input, same level (+0.6 dB), L and R separate.
   - ECHO LVL at maximum: echo about as loud as the dry.
   - X:FX on the Xone from dry to wet: loudness stays put (simulation "New PCB": within 0.7 dB).

If something is off: electrolytic polarity (op-amp sides at 4.5 V, jack sides at 0 V, PT2399 side at 2.5 V),
each 100k from a + input goes to the 4.5 V bias and not GND, both TL072 pin 4 on GND.

## Later: the Arduino
TIME's wiper stays on GND (= SYNC off). The LM393 + MCP4151 stand-ins in `echo_controls_bb.kicad_sch` replace
that wire when you add tempo sync.
