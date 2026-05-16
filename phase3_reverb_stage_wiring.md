# Phase 3 — Reverb Stage Wiring

## Goal

Wire the **Belton BTDR-2H Medium** reverb brick on the breadboard so that the mono output from the existing TL072CP buffer can be fed through the reverb and listened to on speakers. This is a **test build** — we want wet-only reverb out to speakers to confirm the brick works before integrating with the full signal chain.

---

## Current State (already wired)

| Block | Status |
|-------|--------|
| Power supply (RT-65B or equivalent) | ✅ Wired — +5V, ±12V available |
| Stereo-to-mono buffer (TL072CP) | ✅ Wired — one half of TL072 as unity-gain buffer |
| Summing node (2× 1kΩ → node, 100kΩ to ground) | ✅ Wired — passive summing before buffer |

The **mono output** of the TL072CP buffer is our signal source for this stage.

---

## BTDR-2H Module — Quick Reference

### Pinout (left to right, label facing you, pins toward you)

| Pin | Function | Connect to |
|-----|----------|------------|
| 1 | **+5V** | +5V rail (from PSU) |
| 2 | **Power GND** | 0V / GND rail |
| 3 | **Input** | Audio signal (from driver stage) |
| 4 | **Signal GND** | 0V / GND rail (internally connected to pin 2) |
| 5 | **Output 2** | Recovery op-amp input |
| 6 | **Output 1** | Recovery op-amp input |

### Key Electrical Specs

| Parameter | Value |
|-----------|-------|
| Supply voltage | +5V DC regulated |
| Current draw | ~60–100 mA |
| Input impedance | ~10 kΩ |
| Max input voltage | 1.5 V peak |
| Outputs | Internally AC-coupled |
| Decay (Medium) | ~2.5 seconds |

> **Note:** The brick is internally AC-coupled on both input and output. Since our op-amps run on ±12V (signal centered at 0V), no external coupling caps are strictly needed at the brick boundary — but we add one at the input as a safety measure to block any residual DC offset from the buffer stage.

---

## Signal Flow

```
TL072 mono out
      │
      ├── 1µF film cap (AC coupling, safety)
      │
      ├── 4.7kΩ series resistor (current limit / level matching)
      │
      ▼
  BTDR-2H Pin 3 (Input)
      │
  [internal reverb processing]
      │
  Pin 5 ──── 47kΩ ──┐
  Pin 6 ──── 47kΩ ──┤
                     │
                     ▼
              TL072 inverting input (second half)
              ├── Rf = 100kΩ feedback
              ├── Cf = damp pot + cap (variable LPF)
              │
              ▼
          TL072 output → speakers (via output cap if needed)
```

---

## Wiring Steps

### Step 1 — Power the BTDR-2H

1. Place the BTDR-2H on the breadboard. Orient it so the label text faces you and pins point down into the board.
2. **Pin 1** → +5V rail
3. **Pin 2** → GND rail
4. **Pin 4** → GND rail (redundant but good practice)
5. Add a **100nF ceramic bypass cap** between pin 1 and pin 2, as close to the brick as possible — this filters digital noise from the internal PT2399s.
6. *(Optional but recommended)* Add a **10µF electrolytic** in parallel for bulk decoupling (+5V to GND near the brick).

> Parts from BOM: 100nF ceramics (1C20X7R104K050B) and 10µF electrolytics (EEA-FC1E100).

---

### Step 2 — Drive the BTDR-2H Input

The mono output of the TL072 buffer swings around 0V (±12V rails). The BTDR-2H expects a signal up to 1.5V peak into ~10kΩ. Your mixer output level (passive summing with 100kΩ to ground) is already well attenuated, but we add a series resistor for safety and impedance matching.

1. From the **TL072 buffer output pin (pin 1 or pin 7**, depending on which half you used):
   - Connect a **1µF film capacitor** in series (AC coupling safety — blocks any DC offset). BOM part: `MKS2-1/63/10T`.
   - From the other leg of the cap, connect a **4.7kΩ resistor** in series.
   - The other end of the 4.7kΩ goes to **BTDR-2H Pin 3** (Input).

> **Why 4.7kΩ?** Combined with the brick's ~10kΩ input impedance, this forms a voltage divider that attenuates the signal by roughly ×0.68 (−3.3 dB). This keeps the signal safely under the 1.5V peak limit even if the buffer output reaches ~2V peak. It also provides current limiting. If your signal is already very low, you can reduce this to 1kΩ or bridge it entirely for testing.

---

### Step 3 — Sum the Two Reverb Outputs (Mono Recovery)

The BTDR-2H provides two outputs (pin 5 and pin 6) with slightly different reverb character. For mono, we sum them into an inverting op-amp stage using the **second half of the same TL072CP**.

> **Design decision — using only one output vs. summing both:**
> The GGG D-VERB documentation notes that using a single output is sufficient for mono. However, summing both outputs through matched resistors gives a slightly fuller reverb sound due to the internal phase differences between the two taps. For this test, we sum both — if it sounds phasey or thin, you can disconnect one.

**Wiring the recovery/summing amplifier (TL072CP — second op-amp half, pins 5/6/7):**

1. **Pin 5 (Out2)** of BTDR-2H → **47kΩ resistor** → TL072 **pin 6** (inverting input of op-amp B)
2. **Pin 6 (Out1)** of BTDR-2H → **47kΩ resistor** → TL072 **pin 6** (same inverting input node)
3. **Feedback resistor:** 100kΩ from TL072 **pin 7** (output B) back to **pin 6** (inverting input B)
4. **TL072 pin 5** (non-inverting input B) → **GND** (0V reference, since we're on ±12V split supply)

**Gain calculation:**
- Each input sees gain = −Rf / Rin = −100k / 47k ≈ **−2.1** (≈ +6.5 dB per input)
- The brick's outputs are relatively low level, so this makeup gain is appropriate
- The inverting topology inverts polarity — irrelevant for a reverb wet signal

---

### Step 4 — Damp Control (Variable Low-Pass Filter)

The "damp" control rolls off high frequencies from the reverb output, making the tail darker/warmer. This is implemented as a **capacitor in parallel with the feedback resistor**, creating a first-order LPF in the feedback path.

**Option A — Fixed damp (for initial testing):**
- Place a **4.7nF ceramic or film cap** in parallel with the 100kΩ feedback resistor
- Cutoff: f = 1 / (2π × 100k × 4.7n) ≈ **339 Hz** — quite dark, good for lush reverb

**Option B — Variable damp (final build, matches CONTEXT.md):**
- Wire a **100kΩ linear pot** (damp pot, BOM: PTV09A-4020F-B104) in series with a **1nF cap**
- Place this series combination in parallel with the 100kΩ feedback resistor
- Pot fully CW (0Ω): cutoff ≈ 1 / (2π × 100k × 1n) ≈ **1.6 kHz** (brightest)
- Pot fully CCW (100kΩ): cutoff ≈ 1 / (2π × 200k × 1n) ≈ **800 Hz** (darkest)

> For the first breadboard test, **start with Option A** (fixed 4.7nF) or **omit the damp cap entirely** to confirm the circuit works. Swap to Option B once you're satisfied with the reverb tone.

---

### Step 5 — Output to Speakers

Since you're testing against your speakers and the op-amp output is already low-impedance:

1. From TL072 **pin 7** (recovery amp output), connect directly to your speaker amplifier input via a cable/wire.
2. If your speaker amp expects a line-level signal and you're worried about DC offset: add a **10µF electrolytic** in series (+ toward op-amp side), though ±12V op-amps center at 0V so this shouldn't be necessary.
3. **Ground** the speaker amp's ground to the same GND rail.

> **⚠ Do NOT connect the TL072 output directly to passive speakers.** The TL072 cannot drive speaker impedances (4–8Ω). You must go through a speaker amplifier or powered/active speakers.

---

## Parts Required (this stage only)

| Qty | Value | BOM Part Number | Purpose |
|-----|-------|-----------------|---------|
| 1 | BTDR-2H Medium | BTDR-2H | Reverb module |
| 1 | 100nF ceramic | 1C20X7R104K050B | Brick bypass cap |
| 1 | 10µF electrolytic | EEA-FC1E100 | Brick bulk decoupling |
| 1 | 1µF film | MKS2-1/63/10T | AC coupling cap (input) |
| 1 | 4.7kΩ resistor | MRS25000C4701FC100 | Input series R / attenuator |
| 2 | 47kΩ resistor | MRS25000C4702FC100 | Output summing inputs |
| 1 | 100kΩ resistor | MRS25000C1003FC100 | Feedback resistor |
| 1 | 4.7nF cap | *(not in BOM — optional for damp)* | Fixed damp filter |
| — | TL072CP (second half) | TL072CP | Recovery amplifier (already on board) |

> **Note:** 4.7nF capacitor is not in the BOM. For initial testing, omit the damp cap entirely — the circuit will work fine, just brighter. Source small-value caps separately for the variable damp later.

---

## Testing Checklist

- [ ] **Power check (no signal):** Measure +5V at BTDR-2H pin 1 relative to pin 2. Should be 4.9–5.1V.
- [ ] **Ground continuity:** Confirm pin 2 and pin 4 of BTDR-2H are both connected to your main GND rail.
- [ ] **Op-amp rails:** Confirm ±12V on the TL072 (pin 8 = +12V, pin 4 = −12V).
- [ ] **Signal injection:** Feed music/audio into the stereo-to-mono summing node → buffer → reverb input.
- [ ] **Probe brick output:** Touch an audio probe (or scope) to pin 5 and pin 6 individually — you should hear reverb.
- [ ] **Listen at recovery amp output:** TL072 pin 7 → speaker amp. You should hear reverb-only (wet) signal.
- [ ] **Level check:** If the output is too loud/quiet, adjust the feedback resistor (Rf) or the input series resistor (4.7kΩ).
- [ ] **Noise check:** Listen for digital clock noise (high-pitched whine). If present, add more bypass caps on the +5V line or check star grounding.

---

## Troubleshooting

| Symptom | Likely cause | Fix |
|---------|-------------|-----|
| No sound at all | Brick not powered, wrong pin orientation | Check +5V at pin 1, verify pin numbering L→R |
| Dry signal only, no reverb | Input not reaching pin 3 | Probe signal at pin 3 with scope/audio probe |
| Very quiet reverb | Gain too low in recovery stage | Increase Rf (try 220kΩ) or decrease Rin (try 22kΩ) |
| Harsh/digital artifacts | No damp filter, or clock noise leaking | Add damp cap; improve +5V filtering |
| Oscillation/squealing | Feedback loop, wiring error | Check recovery amp wiring; ensure pin 5 (non-inv) is grounded |
| Hum/buzz | Ground loop between PSU and speaker amp | Use star ground; check cable shielding |

---

## Sources & References

### BTDR-2H Datasheet & Pinout
- **Accutronics/Belton BTDR-2H datasheet** — Available from [Tone Tubes](https://tonetubes.co.za) and [SynthCube](https://synthcube.com). Confirms 6-pin layout: +5V / PGND / IN / SGND / OUT2 / OUT1. Specifies +5V regulated supply, 10kΩ input impedance, 1.5V peak max input, internally AC-coupled I/O.
- **Brian Neunaber application notes** — The module designer's original documentation on biasing and interfacing the BTDR-2H with op-amp circuits.

### Reference Circuits
- **"Box of Hall" reverb pedal** — [Tagboard Effects](http://tagboardeffects.blogspot.com) — Community-verified stripboard layout using TL074 (quad op-amp) around the BTDR-2H. Shows input buffer, output summing, and damp filter stages. Our circuit simplifies this to a TL072 (dual) since we already have buffering upstream.
- **GGG D-VERB** — [General Guitar Gadgets](https://generalguitargadgets.com) — Complete kit documentation for BTDR-2/2H builds. Notes that mono operation works fine with a single output pin; summing both is optional. Includes 7805 regulation and output mixing stages.
- **PedalPCB community** — [PedalPCB forums](https://forum.pedalpcb.com) — Discussions on split-supply (±12V) integration with the BTDR-2H. Confirms that the brick's internal AC coupling makes it compatible with bipolar op-amp circuits without additional coupling caps, though adding one is good practice.

### Design Decisions Rationale

| Decision | Rationale | Source |
|----------|-----------|--------|
| AC coupling cap at input (1µF) | Safety measure — BTDR-2H is internally AC-coupled but a cap guarantees zero DC even if buffer has offset | Belton datasheet; PedalPCB community consensus |
| 4.7kΩ series input resistor | Forms voltage divider with 10kΩ Zin, attenuates ~3 dB, protects against overdrive beyond 1.5V peak | Belton datasheet max input spec |
| Summing both outputs (47kΩ each) | Fuller reverb sound from two decorrelated taps; GGG notes single output is also fine | GGG D-VERB docs; Box of Hall schematic |
| 100kΩ feedback = ~×2.1 gain | Makeup gain for the low-level brick output; matches Box of Hall gain structure | Box of Hall schematic; standard inverting summing amp design |
| Damp cap in feedback path | Standard active LPF technique; 4.7nF across 100kΩ gives ~340 Hz rolloff | Box of Hall "Dampen" control; op-amp filter theory |
| No Vref bias needed | ±12V split supply means signal sits at 0V — no virtual ground divider needed unlike 9V single-supply pedals | Standard split-supply op-amp practice |

---

## Decisions & Deferred Items

### ✅ Decision 1 — Damp filter skipped (no caps available)

**Decision:** Skip the damp control entirely for this phase. Wire the recovery amp as a flat-gain inverting summer with no capacitor in the feedback path.

**Consequence:** The reverb output will be **unfiltered and brighter** than the final design. The BTDR-2H's internal PT2399s produce some high-frequency digital artifacts (aliasing, clock residue) that the damp filter would normally soften. Without it:
- The reverb tail may sound slightly **harsh or metallic** on the high end, especially on percussive material.
- This is cosmetic, not functional — the circuit will work correctly and the reverb effect will be clearly audible.
- The difference is most noticeable on cymbals, hi-hats, and sibilant vocals.

**What's needed later:** Source ceramic or film capacitors in the **1nF–10nF** range. Suggested order:
- 4.7nF (C0G/NP0 ceramic or polystyrene film) — for fixed damp testing
- 1nF (C0G/NP0 ceramic) — for the variable damp circuit with the 100kΩ pot

Once caps arrive, the damp circuit described in Step 4 (Option A or B) can be added without any other changes to the wiring.

---

### ✅ Decision 2 — Pre-delay deferred to a later phase

**Decision:** Do not implement pre-delay in this phase. The audio signal goes directly from the TL072 buffer into the BTDR-2H input with no delay element in between.

**Consequence:** The reverb onset will be **immediate** — the wet signal begins the instant the dry signal arrives. In a mix context, this makes the reverb feel "attached" to the source rather than placing the source in a perceived room. For a DJ FX unit processing full stereo mixes, this is noticeable but not critical for testing purposes.

**Why it can't be done with passive components:** Pre-delay is a *time-domain* effect (typically 10–80 ms of silence before the reverb tail begins). This requires an actual delay line — you cannot approximate it with RC filters or phase-shift networks. The options are:

1. **PT2399-based pre-delay** — Use one of the two PT2399 chips as a very short fixed or variable delay (10–80 ms range) placed *before* the BTDR-2H input. This is the most practical approach given your BOM but uses up a PT2399 that's earmarked for echo/delay. A dedicated third PT2399 could be ordered.
2. **BBD (bucket-brigade device)** — Analog delay chips like the MN3207 can produce short delays, but they require a clock driver (MN3102) and are harder to source.
3. **Digital solution** — The ATmega328P could theoretically buffer a short audio delay in RAM, but the 2KB SRAM limits this to ~1 ms at useful sample rates — far too short.

**Recommendation for a future phase:** Dedicate a PT2399 configured for short delay times (pot range limited to ~10–80 ms) as the pre-delay stage. Wire it between the TL072 buffer output and the BTDR-2H input. This will require ordering one additional PT2399 (or repurposing one of the existing two during testing).

---

### ✅ Decision 3 — Wet-only output for testing (dry/wet mix deferred)

**Decision:** This phase outputs **reverb-only (100% wet)** signal to the speakers. No dry signal is mixed in.

**Consequence:** You will hear only the reverb tail with no direct/dry sound. This is actually **ideal for testing** because:
- It lets you evaluate the reverb character (decay, tone, noise floor) in isolation.
- Any problems with the brick, gain staging, or noise will be immediately obvious without being masked by the dry signal.
- You can feed rhythmic material (kick drums, claps) and clearly hear the reverb tail ring out.

**What's needed later:** A summing mixer stage that blends the dry path with the wet reverb path, controlled by the wet level pot (100kΩ log, Alpha RV09). This will be part of the output mixer block described in CONTEXT.md (block order: "output mixer"). In the final design, each effect's wet level is controlled by one of the V2164D's four VCA channels — but a simple resistive or op-amp mixer will suffice for intermediate testing.
