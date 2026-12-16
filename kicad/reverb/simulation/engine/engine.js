// Reverb board (RP2040 + ES8388 codec) — audio engine of the listening test.
// Runs in an AudioWorklet, a ScriptProcessor, or Node (tests).
//
// The board as decided on 16 Dec 2026 (docs/stack-interface.md 6):
//   stereo dry passes at unity in analog; L + R -> mono feed -> codec ADC -> firmware reverb -> codec DAC -> wet L / R,
//   added to the dry. TONE (wet low-pass), LEVEL, DECAY and PRE-DELAY are firmware parameters read from the
//   control board's pots; the pre-delay can follow the tempo sent by the Arduino.
// Signal scale: 1.0 = the codec's full scale at the mono feed. Codec noise floor -95 dBFS (ES8388 ADC 95 dB SNR,
// assumed for the whole conversion).
//
// The two algorithms are the ones the firmware would run:
//   plate   Dattorro's plate (J. Audio Eng. Soc. 1997), modulated tank, pre-delay.
//   hall    8-line modulated feedback delay network, early reflections, pre-delay.

const TWO_PI = 2 * Math.PI;
const MAX_PREDELAY_S = 0.6;

class DelayLine {
  constructor(maxSamples) {
    let size = 1;
    while (size < maxSamples + 4) size <<= 1;
    this.buf = new Float32Array(size);
    this.mask = size - 1;
    this.w = 0;
  }
  // sample written d samples ago (d >= 1)
  tap(d) {
    return this.buf[(this.w - d) & this.mask];
  }
  tapFrac(d) {
    const i = Math.floor(d);
    const f = d - i;
    const a = this.buf[(this.w - i) & this.mask];
    const b = this.buf[(this.w - i - 1) & this.mask];
    return a + (b - a) * f;
  }
  write(x) {
    this.buf[this.w] = x;
    this.w = (this.w + 1) & this.mask;
  }
}

// Schroeder all-pass: H = (z^-n - g) / (1 - g z^-n)
class Allpass {
  constructor(n, g, modDepth = 0) {
    this.n = n;
    this.g = g;
    this.modDepth = modDepth;
    this.line = new DelayLine(Math.ceil(n + modDepth) + 2);
  }
  process(x, mod = 0) {
    const d = this.modDepth ? this.line.tapFrac(this.n + mod * this.modDepth) : this.line.tap(this.n);
    const w = x + this.g * d;
    this.line.write(w);
    return d - this.g * w;
  }
}

class OnePole {
  constructor() {
    this.a = 1;
    this.y = 0;
  }
  setLowpass(fc, fs) {
    this.a = 1 - Math.exp(-TWO_PI * Math.min(fc, 0.45 * fs) / fs);
    return this;
  }
  lp(x) {
    this.y += this.a * (x - this.y);
    return this.y;
  }
  hp(x) {
    return x - this.lp(x);
  }
}

// RBJ biquad low-pass, direct form I
class Biquad {
  constructor() {
    this.b0 = 1; this.b1 = 0; this.b2 = 0; this.a1 = 0; this.a2 = 0;
    this.x1 = 0; this.x2 = 0; this.y1 = 0; this.y2 = 0;
  }
  lowpass(f0, q, fs) {
    const w = TWO_PI * Math.min(f0, 0.45 * fs) / fs;
    const alpha = Math.sin(w) / (2 * q);
    const cw = Math.cos(w);
    const a0 = 1 + alpha;
    this.b0 = (1 - cw) / 2 / a0;
    this.b1 = (1 - cw) / a0;
    this.b2 = this.b0;
    this.a1 = -2 * cw / a0;
    this.a2 = (1 - alpha) / a0;
    return this;
  }
  process(x) {
    const y = this.b0 * x + this.b1 * this.x1 + this.b2 * this.x2 - this.a1 * this.y1 - this.a2 * this.y2;
    this.x2 = this.x1; this.x1 = x;
    this.y2 = this.y1; this.y1 = y;
    return y;
  }
}

// noise from a cheap PRNG (sum of uniforms), unit RMS
class Noise {
  constructor(seed) {
    this.s = seed >>> 0 || 1;
  }
  uniform() {
    this.s ^= this.s << 13; this.s >>>= 0;
    this.s ^= this.s >>> 17;
    this.s ^= this.s << 5; this.s >>>= 0;
    return this.s / 4294967296 - 0.5;
  }
  next() {
    return (this.uniform() + this.uniform() + this.uniform() + this.uniform()) * 1.732;
  }
}

const t60Gain = (delaySamples, t60, fs) => Math.pow(10, -3 * delaySamples / (t60 * fs));

// in-place fast Walsh-Hadamard transform of 8 values, orthonormal
function hadamard8(v) {
  for (let h = 1; h < 8; h <<= 1) {
    for (let i = 0; i < 8; i += h << 1) {
      for (let j = i; j < i + h; j++) {
        const a = v[j];
        const b = v[j + h];
        v[j] = a + b;
        v[j + h] = a - b;
      }
    }
  }
  const k = 1 / Math.sqrt(8);
  for (let i = 0; i < 8; i++) v[i] *= k;
}

// ---------------------------------------------------------------- hall: 8-line modulated FDN
class HallReverb {
  constructor(fs) {
    this.fs = fs;
    this.lengths = [29.1, 34.7, 40.3, 45.9, 51.1, 57.7, 63.1, 69.7].map((ms) => Math.round(ms * 0.001 * fs));
    this.modDepth = 0.35e-3 * fs;
    this.lines = this.lengths.map((n) => new DelayLine(n + this.modDepth * 2 + 4));
    this.damp = this.lengths.map(() => new OnePole().setLowpass(12000, fs));
    this.gains = new Float64Array(8);
    this.v = new Float64Array(8);
    this.diffusers = [5.3, 3.7, 2.3, 1.3].map((ms) => new Allpass(Math.round(ms * 0.001 * fs), 0.6));
    this.inputHp = new OnePole().setLowpass(30, fs);
    this.outLp = [new Biquad().lowpass(19000, 0.707, fs), new Biquad().lowpass(19000, 0.707, fs)];
    this.preDelay = new DelayLine(Math.round(MAX_PREDELAY_S * fs) + 4);
    this.preSamples = 1;
    this.early = new DelayLine(Math.round(0.09 * fs) + 4);
    this.earlyTaps = [[7.1, 0.62, 0.3], [11.3, -0.5, 0.7], [17.9, 0.42, -0.4], [23.3, -0.36, 0.55], [31.7, 0.3, -0.6],
      [41.1, -0.25, 0.2], [53.9, 0.2, -0.3], [67.3, -0.16, 0.45], [79.1, 0.12, -0.2]]
      .map(([ms, a, pan]) => [ms * 0.001 * fs, a * 0.3, pan]);
    this.modPhase = new Float64Array(8).map((_, i) => i * 0.7853);
    this.modRate = [0.31, 0.37, 0.43, 0.47, 0.53, 0.59, 0.61, 0.67].map((hz) => TWO_PI * hz / fs);
    this.signsL = [1, -1, 1, -1, 1, 1, -1, -1];
    this.signsR = [1, 1, -1, -1, 1, -1, -1, 1];
    this.setT60(2.5);
  }
  // T60 set at low frequency; the one-pole low-pass in each line makes the highs die sooner
  setT60(t60) {
    for (let i = 0; i < 8; i++) this.gains[i] = t60Gain(this.lengths[i], t60, this.fs);
  }
  // decay knob 0..1 -> T60 0.8..8 s (log)
  setDecay(k) {
    this.setT60(hallT60(k));
  }
  setPreDelay(ms) {
    this.preSamples = Math.max(1, Math.min(Math.round(ms * 0.001 * this.fs), Math.round(MAX_PREDELAY_S * this.fs)));
  }
  process(x, out) {
    this.preDelay.write(this.inputHp.hp(x));
    const s = this.preDelay.tap(this.preSamples);
    let earlyL = 0;
    let earlyR = 0;
    this.early.write(s);
    for (const [d, a, pan] of this.earlyTaps) {
      const e = this.early.tapFrac(d) * a;
      earlyL += e * (1 - pan) * 0.5;
      earlyR += e * (1 + pan) * 0.5;
    }
    let d = s;
    for (const ap of this.diffusers) d = ap.process(d);
    const v = this.v;
    for (let i = 0; i < 8; i++) {
      this.modPhase[i] += this.modRate[i];
      if (this.modPhase[i] > TWO_PI) this.modPhase[i] -= TWO_PI;
      const read = this.lines[i].tapFrac(this.lengths[i] - this.modDepth * (1 + Math.sin(this.modPhase[i])));
      v[i] = this.damp[i].lp(read) * this.gains[i];
    }
    let wetL = 0;
    let wetR = 0;
    for (let i = 0; i < 8; i++) {
      wetL += v[i] * this.signsL[i];
      wetR += v[i] * this.signsR[i];
    }
    hadamard8(v);
    for (let i = 0; i < 8; i++) this.lines[i].write(v[i] + d * (i & 1 ? -0.5 : 0.5));
    out[0] = this.outLp[0].process(wetL * 0.35 + earlyL);
    out[1] = this.outLp[1].process(wetR * 0.35 + earlyR);
  }
}

const hallT60 = (k) => 0.8 * Math.pow(10, k);

// ---------------------------------------------------------------- plate: Dattorro
class PlateReverb {
  constructor(fs) {
    this.fs = fs;
    const k = fs / 29761;
    const s = (n) => Math.max(1, Math.round(n * k));
    this.s = s;
    this.preDelay = new DelayLine(Math.round(MAX_PREDELAY_S * fs) + 4);
    this.preSamples = 1;
    this.bandwidth = new OnePole().setLowpass(9500, fs);
    this.inputHp = new OnePole().setLowpass(30, fs);
    this.diff = [new Allpass(s(142), 0.75), new Allpass(s(107), 0.75), new Allpass(s(379), 0.625), new Allpass(s(277), 0.625)];
    const excursion = 16 * k;
    this.apL1 = new Allpass(s(672), -0.7, excursion);
    this.dL1 = new DelayLine(s(4453) + 4);
    this.dampL = new OnePole().setLowpass(6000, fs);
    this.apL2 = new Allpass(s(1800), 0.5);
    this.dL2 = new DelayLine(s(3720) + 4);
    this.apR1 = new Allpass(s(908), -0.7, excursion);
    this.dR1 = new DelayLine(s(4217) + 4);
    this.dampR = new OnePole().setLowpass(6000, fs);
    this.apR2 = new Allpass(s(2656), 0.5);
    this.dR2 = new DelayLine(s(3163) + 4);
    this.n = { dL1: s(4453), dL2: s(3720), dR1: s(4217), dR2: s(3163) };
    this.lfo = 0;
    this.lfoRate = TWO_PI * 1.0 / fs;
    this.decay = 0.6;
  }
  // decay knob 0..1 -> tank gain 0.2..0.97
  setDecay(k) {
    this.decay = 0.2 + 0.77 * k;
  }
  setPreDelay(ms) {
    this.preSamples = Math.max(1, Math.min(Math.round(ms * 0.001 * this.fs), Math.round(MAX_PREDELAY_S * this.fs)));
  }
  process(x, out) {
    const s = this.s;
    this.preDelay.write(this.inputHp.hp(x));
    let v = this.bandwidth.lp(this.preDelay.tap(this.preSamples));
    for (const ap of this.diff) v = ap.process(v);
    this.lfo += this.lfoRate;
    if (this.lfo > TWO_PI) this.lfo -= TWO_PI;
    const mod = Math.sin(this.lfo);
    const fromR = this.dR2.tap(this.n.dR2) * this.decay;
    const fromL = this.dL2.tap(this.n.dL2) * this.decay;
    // left half of the tank
    let l = this.apL1.process(v + fromR, mod);
    this.dL1.write(l);
    l = this.dampL.lp(this.dL1.tap(this.n.dL1)) * this.decay;
    l = this.apL2.process(l);
    this.dL2.write(l);
    // right half
    let r = this.apR1.process(v + fromL, -mod);
    this.dR1.write(r);
    r = this.dampR.lp(this.dR1.tap(this.n.dR1)) * this.decay;
    r = this.apR2.process(r);
    this.dR2.write(r);
    // Dattorro's output taps
    const yl = this.dR1.tap(s(266)) + this.dR1.tap(s(2974)) - this.apR2.line.tap(s(1913)) + this.dR2.tap(s(1996))
      - this.dL1.tap(s(1990)) - this.apL2.line.tap(s(187)) - this.dL2.tap(s(1066));
    const yr = this.dL1.tap(s(353)) + this.dL1.tap(s(3627)) - this.apL2.line.tap(s(1228)) + this.dL2.tap(s(2673))
      - this.dR1.tap(s(2111)) - this.apR2.line.tap(s(335)) - this.dR2.tap(s(121));
    out[0] = yl * 0.6;
    out[1] = yr * 0.6;
  }
}

// ---------------------------------------------------------------- model table
// normGain: raw algorithm -> wet at the same RMS as the mono feed (pink noise, default decay).
// Filled in from test_engine.js (calibration.json).
const REVERB_MODELS = {
  plate: {
    name: "Plate (Dattorro)",
    decay: { label: "Decay", def: 0.53 },
    normGain: 1,
    make: (fs) => new PlateReverb(fs),
  },
  hall: {
    name: "Hall (8-line FDN)",
    decay: { label: "Decay (T60 0.8 - 8 s)", def: 0.55 },
    normGain: 1,
    make: (fs) => new HallReverb(fs),
  },
};

const CODEC_NOISE_DBFS = -95;

// ---------------------------------------------------------------- the reverb board
class ReverbEngine {
  constructor(fs, calibration) {
    this.fs = fs;
    if (calibration) {
      for (const key of Object.keys(calibration)) {
        if (REVERB_MODELS[key]) REVERB_MODELS[key].normGain = calibration[key];
      }
    }
    this.params = {
      model: "plate",
      level: 0.6, // REV LVL pot, 0..1
      tone: 0.75, // REV TONE pot, 0..1 -> wet low-pass 1.5 .. 16 kHz
      decay: null, // REV DECAY pot, 0..1; model default when null
      preDelayMs: 0,
      noise: true,
      bypass: false,
      wetOnly: false,
    };
    this.tone = [new OnePole(), new OnePole()];
    this.out = new Float64Array(2);
    this.noise = [new Noise(99), new Noise(12345)];
    this.levelSmooth = 0;
    this.meterCount = 0;
    this.peak = { out: 0, wet: 0, send: 0 };
    this.onMeter = null;
    this.selectModel("plate");
    this.set({});
  }
  selectModel(key) {
    this.modelKey = key;
    this.model = REVERB_MODELS[key];
    this.reverb = this.model.make(this.fs);
  }
  set(p) {
    Object.assign(this.params, p);
    if (this.params.model !== this.modelKey) this.selectModel(this.params.model);
    const toneHz = 1500 * Math.pow(16000 / 1500, this.params.tone);
    this.tone[0].setLowpass(toneHz, this.fs);
    this.tone[1].setLowpass(toneHz, this.fs);
    const k = this.params.decay === null || this.params.decay === undefined ? this.model.decay.def : this.params.decay;
    this.reverb.setDecay(k);
    this.reverb.setPreDelay(this.params.preDelayMs);
  }
  // REV LVL: audio-taper law in firmware, 0 at CCW, 0 dB at CW
  levelGain() {
    const x = this.params.level;
    return x <= 0 ? 0 : (Math.pow(10, 2 * x) - 1) / 99;
  }
  process(inL, inR, outL, outR, n) {
    const p = this.params;
    const target = p.bypass ? 0 : this.levelGain();
    const dryGain = p.wetOnly ? 0 : 1;
    const norm = this.model.normGain;
    const noiseRms = p.noise ? Math.pow(10, CODEC_NOISE_DBFS / 20) : 0;
    for (let i = 0; i < n; i++) {
      const l = inL[i];
      const r = inR[i];
      const send = 0.5 * (l + r);
      this.reverb.process(send, this.out);
      let wl = this.out[0] * norm + this.noise[0].next() * noiseRms;
      let wr = this.out[1] * norm + this.noise[1].next() * noiseRms;
      wl = this.tone[0].lp(wl);
      wr = this.tone[1].lp(wr);
      this.levelSmooth += (target - this.levelSmooth) * 0.002;
      const g = this.levelSmooth;
      outL[i] = l * dryGain + wl * g;
      outR[i] = r * dryGain + wr * g;
      const a = Math.abs(send);
      if (a > this.peak.send) this.peak.send = a;
      const w = Math.max(Math.abs(wl * g), Math.abs(wr * g));
      if (w > this.peak.wet) this.peak.wet = w;
      const o = Math.max(Math.abs(outL[i]), Math.abs(outR[i]));
      if (o > this.peak.out) this.peak.out = o;
    }
    this.meterCount += n;
    if (this.onMeter && this.meterCount > this.fs / 20) {
      this.meterCount = 0;
      this.onMeter(Object.assign({}, this.peak));
      this.peak = { out: 0, wet: 0, send: 0 };
    }
  }
}

if (typeof module !== "undefined") {
  module.exports = { ReverbEngine, REVERB_MODELS, hallT60, Noise, DelayLine, MAX_PREDELAY_S };
}
