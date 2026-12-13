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

### Pinout (verify orientation first)

When the label is facing you (readable) and the pins point down into the breadboard, the module itself is typically marked **`6 5 4 3 2 1` left → right**. That means **pin 1 is the right-most pin** (and is **+5V**).

| Pin | Function | Physical position (label facing you, pins down) | Connect to |
|-----|----------|----------------------------------------------|------------|
| 1 | **+5V** | right-most pin | +5V rail (from PSU) |
| 2 | **Power GND (PGND)** | 2nd from right | 0V / GND rail |
| 3 | **Input (VIN)** | 3rd from right | Audio signal (from buffer/driver stage) |
| 4 | **Signal GND (SGND)** | 4th from right | 0V / GND rail *(note: internally tied to pin 2)* |
| 5 | **Output 2 (VOUT2)** | 2nd from left | Recovery/mix stage input |
| 6 | **Output 1 (VOUT1)** | left-most pin | Recovery/mix stage input |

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
              ├── Cf = optional damp cap/network
              │
              ▼
          TL072 output → speakers (via output cap if needed)
```

---

## Wiring Steps

### Step 1 — Power the BTDR-2H

1. Place the BTDR-2H on the breadboard. Orient it so the label text faces you and pins point down into the board.
2. Confirm the pin order on the module body: **`6 5 4 3 2 1` left → right**, so **pin 1 (+5V)** is on the **right**.
3. **Pin 1** → +5V rail
4. **Pin 2** → GND rail
5. **Pin 4** → GND rail (redundant but good practice)
6. Add a **100nF ceramic bypass cap** between pin 1 and pin 2, as close to the brick as possible — this filters digital noise from the internal PT2399s.
7. *(Optional but recommended)* Add a **10µF electrolytic** in parallel for bulk decoupling (+5V to GND near the brick).

> Parts from BOM: 100nF ceramics (1C20X7R104K050B) and 10µF electrolytics (EEA-FC1E100).

---

### Step 2 — Drive the BTDR-2H Input

The mono output of the TL072 buffer swings around 0V (±12V rails). The BTDR-2H input is **~10kΩ** and is specified for **≤ 1.5V peak**. The module is internally AC-coupled, so a coupling cap is optional here; we still keep one as a “belt & suspenders” DC blocker.

> The BTDR-2 datasheet application circuit uses an **active inverting driver stage** (R1/C1/R2) to set level and apply a strong pre-EQ high-pass. In this phase we’re intentionally keeping the interface simple (buffer → brick) and will add/tune pre-EQ later if needed.

1. From the **TL072 buffer output pin (pin 1 or pin 7**, depending on which half you used):
   - Connect a **1µF film capacitor** in series (AC coupling safety — blocks any DC offset). BOM part: `MKS2-1/63/10T`.
   - From the other leg of the cap, connect a **4.7kΩ resistor** in series.
   - The other end of the 4.7kΩ goes to **BTDR-2H Pin 3** (Input).

> **Why 4.7kΩ?** It’s a simple **pad/current limiter**, not “impedance matching”. With ~10kΩ input impedance it attenuates by about ×0.68 (≈ −3.3 dB). If the brick distorts, increase the series resistor (e.g., 10kΩ) or add a simple divider/trim. If the reverb is too quiet, reduce the series resistor.

---

### Step 3 — Recover the Reverb Output (Mono)

The BTDR-2H provides two outputs (pin 5 and pin 6) with slightly different reverb character. For mono, we sum them into an inverting op-amp stage using the **second half of the same TL072CP**.

> **Design decision — using only one output vs. summing both:**
> Many builds use **only one output** for mono, and (per GGG D‑VERB notes) tying both outputs together for mono doesn’t necessarily sound “deeper”. For this phase you can:
> - **Option A (simplest):** use **one output only** (pin 5 *or* pin 6)
> - **Option B (what we wire below):** sum both outputs through resistors

**Wiring the recovery/summing amplifier (TL072CP — second op-amp half, pins 5/6/7):**

1. **BTDR pin 5 (Output 2)** → **47kΩ resistor** → TL072 **pin 6** (inverting input of op-amp B)
2. **BTDR pin 6 (Output 1)** → **47kΩ resistor** → TL072 **pin 6** (same inverting input node)
3. **Feedback resistor:** 100kΩ from TL072 **pin 7** (output B) back to **pin 6** (inverting input B)
4. **TL072 pin 5** (non-inverting input B) → **GND** (0V reference, since we're on ±12V split supply)

**Gain calculation:**
- Each input sees gain = −Rf / Rin = −100k / 47k ≈ **−2.1** (≈ +6.5 dB per input)
- The brick's outputs are relatively low level, so this makeup gain is appropriate
- The inverting topology inverts polarity — irrelevant for a reverb wet signal

> If the output clips your next device, do **Option A** (use only one BTDR output), or reduce gain (lower Rf and/or increase Rin).

---

### Step 4 — Damp Control (optional, add after basic function works)

The "damp" control rolls off high frequencies from the reverb output, making the tail darker/warmer. This is implemented as a **capacitor in parallel with the feedback resistor**, creating a first-order LPF in the feedback path.

The exact damp topology is flexible, but **avoid very large caps** here unless you intentionally want an extremely dark sound (e.g., 4.7nF across 100kΩ gives a corner in the few-hundred-Hz range).

**Recommended starting points (feedback-cap method):**
- **Fixed damp:** try **330pF–1nF** across the 100kΩ feedback resistor
- **Variable damp:** put your **damp pot** in series with a small cap (e.g., 220pF–1nF) and place that series network in parallel with the feedback resistor

> For the first breadboard test, **omit the damp parts entirely**. Once the reverb works, add a small cap and tune by ear.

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
| 1 | 330pF–1nF cap | *(not in BOM — optional for damp)* | Damp HF rolloff |
| — | TL072CP (second half) | TL072CP | Recovery amplifier (already on board) |

> **Note:** For initial testing, omit the damp cap entirely — the circuit will work fine, just brighter. Source small-value caps later and tune by ear.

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
- **Accutronics/Belton BTDR-2 datasheet (PDF)** — pin functions, specs (VIN max 1.5Vpeak, ZIN 10kΩ, ZOUT 220Ω), and the “Common” note for split-supply vs single-supply: https://pedalpartsandkits.com/content/btdr2.pdf
- Alternate mirror (same datasheet family, includes the pin numbering on the module graphic): https://diy.smallbearelec.com/Library/Datasheets/Belton_BTDR-2.pdf

### Reference Circuits
- **"Box of Hall" reverb pedal** — [Tagboard Effects](http://tagboardeffects.blogspot.com) — Community-verified stripboard layout using TL074 (quad op-amp) around the BTDR-2H. Shows input buffer, output summing, and damp filter stages. Our circuit simplifies this to a TL072 (dual) since we already have buffering upstream.
- **GGG D-VERB** — [General Guitar Gadgets](https://generalguitargadgets.com) — Complete kit documentation for BTDR-2/2H builds. Notes that mono operation works fine with a single output pin; summing both is optional. Includes 7805 regulation and output mixing stages.
- **PedalPCB community** — [PedalPCB forums](https://forum.pedalpcb.com) — Discussions on split-supply (±12V) integration with the BTDR-2H. Confirms that the brick's internal AC coupling makes it compatible with bipolar op-amp circuits without additional coupling caps, though adding one is good practice.

### Design Decisions Rationale

| Decision | Rationale | Source |
|----------|-----------|--------|
| AC coupling cap at input (1µF) | Safety measure — BTDR-2H is internally AC-coupled but a cap guarantees zero DC even if buffer has offset | Belton datasheet; PedalPCB community consensus |
| 4.7kΩ series input resistor | Forms voltage divider with 10kΩ Zin, attenuates ~3 dB, protects against overdrive beyond 1.5V peak | Belton datasheet max input spec |
| Summing both outputs (47kΩ each) | Optional for mono; many builds use a single output, and summing both isn’t required for a good mono result | GGG D-VERB docs; Belton datasheet (“stereo outputs may be summed for mono”) |
| 100kΩ feedback = ~×2.1 gain | Starting-point makeup gain for wet-only test; adjust Rf/Rin as needed for your speaker amp input | Standard inverting summing amp design |
| Damp = small HF rolloff | Implement after basic function works; use small caps (hundreds of pF to ~1nF range) and tune by ear | Box of Hall / Verb-style builds; general RC filter practice |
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
