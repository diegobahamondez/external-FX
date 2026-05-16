# BPM Engine — Implementation Plan

## Goal

Design and implement the BPM engine block: the ATmega328P-PU firmware, display, user interface, and — most importantly — the analog control signals that set the delay time of two PT2399 chips and the gate chop rhythm of the V2164D VCA.

---

## How the ATmega Controls Delay & Echo — Signal-Level Explanation

This section answers *"what signals are involved?"* from the ground up.

### The PT2399 Pin 6 Mechanism

The PT2399 is a digital echo/delay IC with an **internal VCO (voltage-controlled oscillator)** whose frequency determines the sample clock, and therefore the delay time.

```
                       PT2399 (inside the IC)
                       ┌──────────────────────┐
   Pin 6 ──────────────┤  VCO control input    │
   (external R to GND) │  Internal Vref ≈ 2.5V │
                       │         │              │
                       │     ┌───┴───┐          │
                       │     │  VCO  │──► ADC clock ──► delay RAM
                       │     └───────┘          │
                       └──────────────────────┘
```

**Key facts:**
- Pin 6 holds an **internal 2.5 V reference**.
- A resistor from Pin 6 to GND **sinks current** through that reference.
- **More current → higher clock frequency → shorter delay.**
- **Less current (higher R) → lower clock → longer delay.**
- The relationship is approximately **linear**: `delay (ms) ≈ 11.46 × R(kΩ) + 29.7`

| R (Pin 6 → GND) | Approx. Delay |
|:---:|:---:|
| 2 kΩ (minimum safe) | ~50 ms |
| 6 kΩ | ~100 ms |
| 15 kΩ | ~200 ms |
| 25 kΩ | ~300 ms |
| 50 kΩ | ~600 ms |

> [!CAUTION]
> If Pin 6 resistance drops below ~2 kΩ during power-up, the PT2399 **latches up** and stops working. A fixed series resistor (2–2.2 kΩ) must always be in the path.

### Why the ATmega Needs an Electronic "Pot Replacement"

In a normal delay pedal, a **50 kΩ potentiometer** connects Pin 6 to ground. You turn the knob → resistance changes → delay time changes. Simple.

But here's the problem: **the ATmega can't turn a physical knob.** It can only output digital signals (HIGH/LOW, 0V/5V) and PWM square waves. Yet the PT2399 expects a **smooth, stable analog resistance** on Pin 6 — not a digital signal.

So we need a "translator" — something that takes a digital command from the ATmega and presents a clean analog resistance to Pin 6. Without this, BPM sync is impossible. There are only two ways to do this:

---

#### Option A — Digital Potentiometer (MCP4131, SPI) ← Recommended

A **digital potentiometer** is literally a variable resistor on a chip. Instead of a physical wiper moved by a shaft, it has an electronic wiper moved by SPI commands. From the PT2399's perspective, it looks and behaves *exactly* like a normal pot — it's just that the ATmega sets its position instead of your finger.

```
  ATmega328P                    MCP4131                 PT2399
  ┌──────────┐   SPI bus    ┌───────────┐           ┌──────────┐
  │ MOSI (11)├─────────────►│ SDI       │           │          │
  │ SCK  (13)├─────────────►│ SCK       │           │          │
  │ CS   (Dx)├─────────────►│ CS        │           │          │
  │          │              │           │   wiper   │          │
  │          │              │ P0W ──────┼───[2.2k]──┤ Pin 6    │
  │          │              │ P0B ──────┼───► GND   │          │
  │          │              │ P0A ──────┼───► (open)│          │
  └──────────┘              └───────────┘           └──────────┘
```

- **MCP4131-503** = 50 kΩ, 129 steps (0–128), SPI.
- The ATmega sends a 2-byte SPI command to set the wiper position (0 = ~0 Ω, 128 = ~50 kΩ).
- A **2.2 kΩ fixed resistor in series** between the wiper and Pin 6 prevents latch-up.
- Total resistance range: 2.2 kΩ → 52.2 kΩ → delay range ~50–630 ms.
- **Two MCP4131s needed** — one per PT2399 (echo + delay). They share MOSI/SCK, each gets its own CS pin.
- Resolution: 50 kΩ / 129 ≈ **388 Ω/step** ≈ **4.4 ms/step**. Fine enough for musical BPM sync.

**Why this is the best option:** The MCP4131 outputs a real, stable resistance — no noise, no ripple, no filtering needed. The PT2399 can't tell the difference between this and a physical pot. Code is trivial (2-byte SPI transfer). Cost: ~€1 each.

---

#### Option B — Filtered PWM + Transistor Current Sink

The alternative is to use the ATmega's PWM output (a 0–5V square wave) and filter it into a smooth DC voltage with a capacitor, then use that voltage to control a transistor that sinks current from Pin 6.

```
  ATmega328P           R-C Filter         NPN Transistor        PT2399
  ┌──────────┐        ┌────────┐          ┌─────┐           ┌──────────┐
  │ PWM (D9) ├──[10k]─┤ 10µF   ├──smooth──┤ B   │           │          │
  │          │        │  ↓GND  │   DC     │     │           │          │
  │          │        └────────┘          │ C───┼───[2.2k]──┤ Pin 6    │
  │          │                            │ E───┼───► GND   │          │
  └──────────┘                            └─────┘           └──────────┘
```

- **Pro:** No extra IC needed, uses parts already in BOM.
- **Con:** The PT2399's clock circuit is **extremely sensitive** to noise. If the RC filter doesn't perfectly smooth the PWM, any residual ripple becomes audible as a high-pitched whine or warble in the delayed audio. The transistor's VBE (~0.65V) also introduces non-linearity that complicates the delay-time calibration.

> [!IMPORTANT]
> **Recommendation: Use Option A (MCP4131).** It's simpler to implement, produces zero noise, and costs ~€2 total. The PWM approach works but requires careful analog filter tuning to avoid degrading the PT2399's already lo-fi audio quality.

---

### How the ATmega Controls the Gate (V2164D) — Full Explanation

#### What the gate effect does

The gate (or "chop") effect is like an **automatic kill switch** that cuts the audio on and off rhythmically, synced to the BPM. Think of it like someone rapidly toggling the channel fader between full and zero on every beat (or half-beat, etc.).

To do this electronically, we need a voltage-controlled volume knob — something that can be told "full volume" or "silence" by a voltage signal from the ATmega. That's what the **V2164D VCA** (Voltage Controlled Amplifier) is.

#### How the V2164D works

The V2164D is a **quad VCA** — four independent voltage-controlled amplifiers in one chip. Each channel has:
- An **audio input** (the signal to be chopped)
- A **control voltage (CV) input** (determines the volume)
- A **current output** (needs an op-amp to convert back to voltage)

```
  Audio signal in ──►┌─────────────────┐
                     │  V2164D channel  │──► current output ──► [TL072 I-to-V converter] ──► audio out
  Control voltage ──►│  (VCA)           │
                     └─────────────────┘
```

**The CV controls the volume like this:**

| CV voltage | Gain | What you hear |
|:---:|:---:|:---|
| 0 V | Unity (0 dB) | Full volume — audio passes through unchanged |
| +1.0 V | −30 dB | Very quiet |
| +2.0 V | −60 dB | Barely audible |
| +3.3 V | −100 dB | Silence — audio is effectively muted |

The response is **exponential**: −33 mV per dB. This is actually ideal for audio because our ears perceive volume logarithmically.

> [!NOTE]
> The V2164D output is a **current**, not a voltage. You must use a TL072 configured as a current-to-voltage converter (just an op-amp with a feedback resistor from output to inverting input, signal into inverting input) to get a usable audio signal out.

#### How the ATmega drives the gate

The ATmega needs to produce a voltage that alternates between **0 V** (gate open, audio passes) and **~3.3 V** (gate closed, audio muted) on a BPM-synced rhythm.

Here's the complete signal chain:

```
  ATmega328P              RC Low-Pass Filter        TL071 Buffer         V2164D
  ┌──────────┐           ┌─────────────────┐       ┌───────────┐       ┌─────────┐
  │          │  31 kHz   │                 │ smooth│           │ clean │         │
  │ PWM pin  ├──[10k]────┤──┬── 100nF ──GND│──DC──►│ +  out────┼──CV──►│ CV in   │
  │ (D9)     │           │  │              │       │ -  ↰Rf    │       │         │
  │          │           │  └── 100nF ──GND│       └───────────┘       │ Ain ◄── audio
  └──────────┘           └─────────────────┘                          │ Aout──► I-to-V
                          (2-pole filter removes                      └─────────┘
                           the 31 kHz PWM carrier)
```

**Step by step:**

1. **ATmega outputs PWM on pin D9** — a 31 kHz square wave whose duty cycle encodes the desired voltage:
   - Duty cycle = 0% → output smooths to ~0 V → gate OPEN
   - Duty cycle = 66% → output smooths to ~3.3 V → gate CLOSED

2. **RC filter removes the 31 kHz switching** — two cascaded RC stages (10 kΩ + 100 nF each, cutoff ~160 Hz) smooth the square wave into a stable DC level. The 31 kHz PWM frequency is >100× above the filter cutoff, so it's attenuated by >40 dB — inaudible.

3. **TL071 buffer** — the op-amp ensures the filtered voltage is stable and can drive the V2164D's CV input without being loaded down.

4. **V2164D responds to the CV** — when the voltage is 0 V, audio passes. When it jumps to 3.3 V, audio is silenced.

5. **The ATmega toggles between these two states on a BPM-derived timer:**
   - At 120 BPM with 1/4 division: toggle every 500 ms
   - At 120 BPM with 1/2 division: toggle every 250 ms
   - The **hold pot** controls how long the gate stays closed within each cycle (duty cycle of the chop)

#### Attack/release — what shapes the chop transitions

The **attack** and **release** controls determine whether the gate opens/closes *instantly* (hard chop, like a DJ kill switch) or *gradually* (soft chop, like a fade in/out).

**How this works in practice:**

The ATmega outputs a hard square wave — it jumps instantly from "open" to "closed". The question is what happens to that square wave *before* it reaches the V2164D:

```
  ATmega PWM output              After attack/release shaping
  (hard square wave)             (smoothed transitions)

  3.3V ┤████████        ████     3.3V ┤  ╱──────╲      ╱──
       │        │       │             │ ╱        ╲    ╱
    0V ┤────────████████──── →   0V  ┤╱          ╲──╱
       └──────────────────         └──────────────────
        gate    gate    gate          attack  release
        closed  open    closed        (fade   (fade
                                       in)     out)
```

**Option A (analog shaping — recommended):** The attack and release pots are part of an RC network between the PWM filter output and the V2164D CV input. The pot + capacitor physically slow down the voltage transitions:
- **Attack pot** controls how fast the voltage *drops* from 3.3 V to 0 V (how fast the gate opens / audio fades in)
- **Release pot** controls how fast the voltage *rises* from 0 V to 3.3 V (how fast the gate closes / audio fades out)
- Pots fully CCW = instant transitions (hard chop). Pots CW = slow fades (smooth chop).
- This is entirely passive/analog — the ATmega firmware doesn't need to know about attack/release at all.

**Option B (digital shaping):** The ATmega reads the attack/release pot positions via ADC inputs and generates a *ramped* PWM output (gradually increasing/decreasing duty cycle over several milliseconds instead of jumping instantly). More complex firmware, but doesn't need the analog RC shaping network.

> [!TIP]
> **Option A (analog shaping) is recommended.** It keeps the firmware simple (just output a hard on/off signal), uses passive components you already have, and the analog shaping naturally sounds smooth. Standard approach in VCA-based gate effects.

> [!NOTE]
> Unlike the PT2399 case, **PWM-to-CV works perfectly for the gate.** The gate doesn't need a stable resistance — it needs a voltage that switches between two levels. The 31 kHz PWM carrier is easily filtered, and any tiny residual ripple is masked by the audio being chopped. No digital pot needed here.

---

### BPM → Delay Time Math

The ATmega needs to convert a BPM value + note division into a target delay time in milliseconds:

```
delay_ms = (60000 / BPM) × division_factor

where division_factor:
  1/4 note = 1.0    (quarter note = one beat)
  1/2 note = 0.5    (eighth note = half a beat)
  3/4 note = 0.75   (dotted eighth)
```

**Example at 120 BPM:**
| Division | delay_ms | R needed (Pin 6) |
|:---:|:---:|:---:|
| 1/4 | 500 ms | ~41 kΩ |
| 1/2 | 250 ms | ~19 kΩ |
| 3/4 | 375 ms | ~30 kΩ |

The ATmega computes this, then sets the MCP4131 wiper to the position that gives the closest resistance.

---

## System Architecture

```mermaid
graph TB
    subgraph "User Interface"
        TAP[Tap Tempo Button]
        DIV1[Echo Division Btn]
        DIV2[Delay Division Btn]
        DIV3[Gate Division Btn]
        SW[Auto/Manual Toggle]
        TM[TM1637 Display]
    end

    subgraph "ATmega328P"
        BPM_DET[BPM Detection<br/>tap tempo / auto-detect]
        DIV_MGR[Division Manager<br/>per-effect 1/4, 1/2, 3/4]
        CALC[Delay Calculator<br/>ms = 60000/BPM × div]
        SPI_OUT[SPI Driver<br/>MCP4131 commands]
        PWM_OUT[PWM Driver<br/>gate CV generation]
        DISP[Display Driver<br/>TM1637 protocol]
    end

    subgraph "Analog Control"
        DP1[MCP4131 #1<br/>Echo digipot]
        DP2[MCP4131 #2<br/>Delay digipot]
        FILT[PWM filter +<br/>buffer op-amp]
    end

    subgraph "Effect Circuits"
        PT1[PT2399 #1<br/>Echo — Pin 6]
        PT2[PT2399 #2<br/>Delay — Pin 6]
        VCA[V2164D Ch.1<br/>Gate CV in]
    end

    TAP --> BPM_DET
    SW --> BPM_DET
    DIV1 --> DIV_MGR
    DIV2 --> DIV_MGR
    DIV3 --> DIV_MGR
    BPM_DET --> CALC
    DIV_MGR --> CALC
    CALC --> SPI_OUT
    CALC --> PWM_OUT
    BPM_DET --> DISP
    DIV_MGR --> DISP
    SPI_OUT --> DP1 --> PT1
    SPI_OUT --> DP2 --> PT2
    PWM_OUT --> FILT --> VCA
    DISP --> TM
```

---

## ATmega328P Pin Assignment

| ATmega Pin | Arduino Pin | Function | Connects to |
|:---:|:---:|:---|:---|
| PC0 (23) | A0 | Envelope follower input (ADC) | LM393 envelope output or direct envelope |
| PD2 (4) | D2 | TM1637 DIO | Display data |
| PD3 (5) | D3 | TM1637 CLK | Display clock |
| PD4 (6) | D4 | Tap tempo button | Tactile button to GND (INPUT_PULLUP) |
| PD5 (11) | D5 | Echo division button | Tactile button to GND |
| PD6 (12) | D6 | Delay division button | Tactile button to GND |
| PD7 (13) | D7 | Gate division button | Tactile button to GND |
| PB0 (14) | D8 | Auto/Manual toggle switch | SPDT switch |
| PB1 (15) | D9 | Gate PWM output (Timer1 OC1A) | RC filter → V2164D CV |
| PB3 (17) | D11 | SPI MOSI | MCP4131 SDI (shared) |
| PB5 (19) | D13 | SPI SCK | MCP4131 SCK (shared) |
| PB2 (16) | D10 | SPI CS — Echo digipot | MCP4131 #1 CS |
| PC1 (24) | A1 | SPI CS — Delay digipot | MCP4131 #2 CS |
| PB4 (18) | D12 | BPM beat LED | Green LED via 470 Ω |
| PB6 (9) | XTAL1 | 16 MHz crystal | Crystal + 22 pF load caps |
| PB7 (10) | XTAL2 | 16 MHz crystal | Crystal + 22 pF load caps |

> [!NOTE]
> 4 buttons use internal pull-ups (no external resistors needed). All buttons are active-low (pressed = GND).

---

## BPM Detection Subsystem

### Mode 1 — Manual Tap Tempo

1. User presses the tap button repeatedly.
2. ATmega measures `millis()` interval between presses.
3. Averages the last 4 intervals for stability.
4. `BPM = 60000 / avg_interval_ms`
5. Clamp BPM to usable range: **60–200 BPM** (beyond this, PT2399 delay values become impractical).

### Mode 2 — Auto-Detect (Envelope Follower + LM393)

```
  Audio from       TL072 half-wave      RC envelope       LM393 comparator      ATmega
  signal path      rectifier            follower           (beat pulses)         pin A0 or D-int
  ──────────► ──[diode + op-amp]──► ──[R·C filter]──► ──[+ vs threshold]──► ──────────►
                                    τ ≈ 20–50 ms         sensitivity pot        interrupt or ADC
```

1. A half-wave rectifier (using one half of a TL072 + signal diode) extracts the positive envelope.
2. An RC network (R = 47 kΩ, C = 1 µF → τ ≈ 47 ms) smooths it into a "loudness" curve.
3. The LM393 comparator compares this envelope against a threshold set by the **BPM sensitivity pot** (100 kΩ lin, already in BOM).
4. The LM393 output is **open-collector** → needs a 10 kΩ pull-up to +5 V.
5. The output is a clean digital pulse: HIGH when a beat transient crosses the threshold.
6. The ATmega reads this as a **pin-change interrupt** and measures intervals, same as tap tempo.
7. A low-pass filter in software (moving average of last 8 intervals, rejecting outliers >2× or <0.5× the running average) smooths the BPM reading.

> [!WARNING]
> Auto-detect is the **hardest part** to get right. Start with tap tempo only. Auto-detect can be added later as a refinement — the hardware (envelope follower + LM393) is independent and can be wired after the core BPM engine works.

---

## Proposed Changes

### New Parts Required (not in current BOM)

| Qty | Part | Value | Purpose | Est. Cost |
|:---:|:---|:---|:---|:---:|
| 2 | MCP4131-503E/P | 50 kΩ SPI digipot, DIP-8 | PT2399 delay time control | ~€1 ea |
| 2 | DIP-8 socket | Machined pin | For MCP4131s | (have 15 in BOM) |
| 2 | 2.2 kΩ resistor | Metal film | Anti-latch-up series R | (have 10 in BOM ✓) |
| 1 | Signal diode | 1N4148 | Envelope rectifier | ~€0.10 |
| 1 | 10 kΩ pull-up resistor | Metal film | LM393 open-collector | (have 10 in BOM ✓) |

> [!IMPORTANT]
> The **MCP4131-503E/P** (50 kΩ, DIP-8) is the only critical part not yet ordered. Available from Mouser. Order 2 (+ 1 spare recommended). You already have enough DIP-8 sockets, 2.2 kΩ resistors, and 10 kΩ resistors in the BOM.

---

### Firmware Modules

#### [NEW] `bpm_engine.ino` — Main sketch

Top-level Arduino sketch containing:
- `setup()`: init SPI, display, buttons, interrupts
- `loop()`: read buttons, update BPM, compute delay times, update display
- ISR for auto-detect beat pulse

#### [NEW] `delay_control.h / .cpp` — PT2399 delay time setter

- `void setDelayTime(uint8_t channel, uint16_t delay_ms)` — converts ms to MCP4131 wiper position and sends SPI command
- Handles the `delay_ms ≈ 11.46 × R(kΩ) + 29.7` mapping (inverted to solve for R, then for wiper position)
- Enforces min/max resistance limits

#### [NEW] `gate_control.h / .cpp` — V2164D gate rhythm generator

- Uses Timer1 to generate a BPM-synced square wave on the PWM pin
- Duty cycle = hold time / beat period
- Handles attack/release shaping (if implemented in firmware vs. analog RC)

#### [NEW] `bpm_detect.h / .cpp` — Tap tempo & auto-detect

- Tap tempo: debounced button, 4-tap moving average
- Auto-detect: ISR-driven interval measurement, 8-beat moving average with outlier rejection
- Mode switch (auto/manual toggle)

#### [NEW] `display.h / .cpp` — TM1637 wrapper

- Shows BPM (e.g., `" 120"`)
- On division button press: briefly shows `"1/4"`, `"1/2"`, `"3/4"` for 1 second, then reverts to BPM

---

### Schematic Work (KiCad)

#### [NEW] `kicad/bpm_engine.kicad_sch`

New hierarchical sheet containing:
- ATmega328P-PU with 16 MHz crystal, decoupling caps, ISP header
- TM1637 module connector (4 pins: VCC, GND, DIO, CLK)
- 4× tactile button footprints (tap + 3 divisions)
- Auto/manual toggle switch
- MCP4131 #1 and #2 with SPI bus and anti-latch-up resistors
- LM393 comparator with envelope follower front-end
- Gate PWM filter (RC + TL071 buffer)
- BPM beat LED with 470 Ω series resistor

---

## Implementation Order

| Phase | What | Dependencies |
|:---:|:---|:---|
| **1** | Wire ATmega328P on breadboard + crystal + ISP header. Burn bootloader. Blink test. | ATmega, crystal, caps — all in BOM |
| **2** | Wire TM1637 display. Upload sketch that shows "8888". | TM1637 module — already bought |
| **3** | Add tap tempo button. Firmware: measure intervals, compute BPM, show on display. | Button — in BOM |
| **4** | Add division buttons. Firmware: cycle divisions, show on display. | Buttons — in BOM |
| **5** | **Order MCP4131s.** Wire one MCP4131 to ATmega via SPI. Test with multimeter: verify resistance changes match expected values. | ⚠ MCP4131 — **NOT YET ORDERED** |
| **6** | Connect MCP4131 wiper to PT2399 Pin 6 (with 2.2 kΩ series R). Test: tapping BPM changes delay time audibly. | PT2399 circuit must be wired first |
| **7** | Wire second MCP4131 for the second PT2399. | Same as above |
| **8** | Wire gate PWM output → RC filter → buffer → V2164D CV. Test: gate chops audio rhythmically. | V2164D circuit must be wired first |
| **9** | Wire envelope follower + LM393 for auto-detect. Test with music. | TL072, LM393, diode |
| **10** | KiCad schematic for the full BPM engine block. | All testing complete |

---

## Verification Plan

### Automated / Bench Tests
- **Phase 1:** Upload blink sketch via ISP → LED blinks = ATmega alive
- **Phase 3:** Tap at known BPM (use phone metronome at 120 BPM) → display should read 118–122
- **Phase 5:** Use multimeter on MCP4131 wiper: send wiper=0 → read ~0 Ω; wiper=128 → read ~50 kΩ
- **Phase 6:** Feed music → tap at the beat → delay should snap to the beat audibly
- **Phase 8:** Feed music → tap → gate should chop the audio rhythmically

### Manual Verification
- Listen for PT2399 latch-up (silence or oscillation on power-cycle) — ensure anti-latch-up resistor works
- Listen for PWM whine in gate output — adjust RC filter if present
- Test all 3 division settings per effect
- Test auto/manual toggle

---

## Resolved Questions

- ✅ **Note divisions** — 1/4, 1/2, 3/4 as per CONTEXT.md. Confirmed.
- ✅ **Manual pot override** — Skipped. MCU controls delay time exclusively via digipot. No manual pot in the circuit.

---

## Open Questions

> [!IMPORTANT]
> **1. MCP4131 approval** — Now that you understand *why* a digital potentiometer is needed (the ATmega can't produce a physical resistance — it needs an electronic translator), are you OK ordering 2–3 MCP4131-503E/P (50 kΩ, DIP-8) from Mouser? ~€1 each. They use your existing DIP-8 sockets. This is the only new part needed.

> [!NOTE]
> **2. Gate attack/release shaping** — I recommend **Option A (analog RC shaping)** as explained in the gate section above. The pots physically shape the on/off transitions, keeping firmware simple. Does that approach make sense to you, or would you prefer the ATmega to handle it digitally?
