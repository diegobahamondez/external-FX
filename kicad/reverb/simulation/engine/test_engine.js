// node test_engine.js
// 1. Calibrates both algorithms to the loudness of the mono feed (pink noise, default setting) -> calibration.json
// 2. Impulse responses at the default setting -> ir_<model>.f32 (stereo interleaved, 48 kHz) and test_results.json:
//    T60 (broadband and per octave band), echo density, stability at the longest decay, pre-delay,
//    and the delay memory the RP2040 firmware would need (16-bit samples).

const fs = require("fs");
const path = require("path");
const { ReverbEngine, REVERB_MODELS, Noise, DelayLine } = require("./engine.js");

const RATE = 48000;
const here = __dirname;

function pinkNoise(n, seed) {
  // Paul Kellet's refined pink filter on white noise
  const white = new Noise(seed);
  const out = new Float64Array(n);
  let b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
  for (let i = 0; i < n; i++) {
    const w = white.next();
    b0 = 0.99886 * b0 + w * 0.0555179;
    b1 = 0.99332 * b1 + w * 0.0750759;
    b2 = 0.96900 * b2 + w * 0.1538520;
    b3 = 0.86650 * b3 + w * 0.3104856;
    b4 = 0.55000 * b4 + w * 0.5329522;
    b5 = -0.7616 * b5 - w * 0.0168980;
    out[i] = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362;
    b6 = w * 0.115926;
  }
  return out;
}

function rms(a, start = 0, end = a.length) {
  let s = 0;
  for (let i = start; i < end; i++) s += a[i] * a[i];
  return Math.sqrt(s / (end - start));
}

function runRaw(key, input, decayOverride, preDelayMs = 0) {
  const reverb = REVERB_MODELS[key].make(RATE);
  reverb.setDecay(decayOverride === undefined ? REVERB_MODELS[key].decay.def : decayOverride);
  reverb.setPreDelay(preDelayMs);
  const out = [new Float64Array(input.length), new Float64Array(input.length)];
  const o = new Float64Array(2);
  for (let i = 0; i < input.length; i++) {
    reverb.process(input[i], o);
    out[0][i] = o[0];
    out[1][i] = o[1];
  }
  return out;
}

// 2nd-order band-pass (RBJ, constant 0 dB peak) for octave-band T60
function bandpass(x, f0, fsr) {
  const w = 2 * Math.PI * f0 / fsr;
  const q = 1.414;
  const alpha = Math.sin(w) / (2 * q);
  const a0 = 1 + alpha;
  const b0 = alpha / a0, b2 = -alpha / a0, a1 = -2 * Math.cos(w) / a0, a2 = (1 - alpha) / a0;
  const y = new Float64Array(x.length);
  let x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  for (let i = 0; i < x.length; i++) {
    const v = b0 * x[i] + b2 * x2 - a1 * y1 - a2 * y2;
    x2 = x1; x1 = x[i]; y2 = y1; y1 = v; y[i] = v;
  }
  return y;
}

// Schroeder backward integration, T60 from the -5 .. -25 dB slope (T20 x 3)
function t60(ir) {
  const n = ir.length;
  const edc = new Float64Array(n);
  let acc = 0;
  for (let i = n - 1; i >= 0; i--) {
    acc += ir[i] * ir[i];
    edc[i] = acc;
  }
  const total = edc[0];
  if (!(total > 0)) return null;
  let i5 = -1, i25 = -1;
  for (let i = 0; i < n; i++) {
    const db = 10 * Math.log10(edc[i] / total);
    if (i5 < 0 && db <= -5) i5 = i;
    if (i25 < 0 && db <= -25) { i25 = i; break; }
  }
  if (i5 < 0 || i25 < 0) return null;
  // least-squares slope between the two points
  let sx = 0, sy = 0, sxx = 0, sxy = 0, m = 0;
  for (let i = i5; i <= i25; i += 16) {
    const x = i / RATE;
    const y = 10 * Math.log10(edc[i] / total);
    sx += x; sy += y; sxx += x * x; sxy += x * y; m++;
  }
  const slope = (m * sxy - sx * sy) / (m * sxx - sx * sx);
  return -60 / slope;
}

// Normalised echo density (Abel & Huang): 1 = Gaussian-like (dense), low = separate echoes audible
function echoDensity(ir, centreMs, windowMs = 20) {
  const half = Math.round(windowMs * 0.0005 * RATE);
  const c = Math.round(centreMs * 0.001 * RATE);
  const s = rms(ir, c - half, c + half);
  if (!(s > 0)) return 0;
  let outside = 0;
  for (let i = c - half; i < c + half; i++) if (Math.abs(ir[i]) > s) outside++;
  return outside / (2 * half) / 0.3173;
}

const results = { rate: RATE, models: {} };
const calibration = {};

for (const key of Object.keys(REVERB_MODELS)) {
  const m = REVERB_MODELS[key];
  // --- calibration: wet RMS = send RMS for pink noise
  const noise = pinkNoise(RATE * 12, 4242);
  const peak = noise.reduce((a, v) => Math.max(a, Math.abs(v)), 0);
  for (let i = 0; i < noise.length; i++) noise[i] *= 0.25 / peak;
  const wet = runRaw(key, noise);
  const settle = RATE * 4;
  const wetRms = (rms(wet[0], settle) + rms(wet[1], settle)) / 2;
  const sendRms = rms(noise, settle);
  const norm = sendRms / wetRms;
  calibration[key] = Number(norm.toPrecision(5));

  // --- impulse response at the default setting
  const len = RATE * 10;
  const impulse = new Float64Array(len);
  impulse[0] = 1;
  const ir = runRaw(key, impulse);
  for (const ch of ir) for (let i = 0; i < len; i++) ch[i] *= norm;
  const mono = ir[0].map((v, i) => 0.5 * (v + ir[1][i]));
  const bands = {};
  for (const f of [250, 1000, 4000]) {
    const v = t60(bandpass(mono, f, RATE));
    bands[f + " Hz"] = v === null ? null : Number(v.toFixed(2));
  }
  // first arrival and correlation between L and R tails
  let first = 0;
  const thr = Math.max(...mono.slice(0, RATE).map(Math.abs)) * 0.05;
  while (first < len && Math.abs(mono[first]) < thr) first++;
  let sLL = 0, sRR = 0, sLR = 0;
  for (let i = RATE * 0.2; i < RATE * 1.5; i++) {
    sLL += ir[0][i] * ir[0][i];
    sRR += ir[1][i] * ir[1][i];
    sLR += ir[0][i] * ir[1][i];
  }
  // stability: longest decay setting, 30 s impulse response must keep falling
  let stable = true;
  let tailDb = null;
  if (m.decay) {
    const longImpulse = new Float64Array(RATE * 30);
    longImpulse[0] = 1;
    const longIr = runRaw(key, longImpulse, 1.0);
    const early = rms(longIr[0], RATE * 1, RATE * 2);
    const late = rms(longIr[0], RATE * 28, RATE * 30);
    tailDb = 20 * Math.log10(late / early);
    stable = Number.isFinite(late) && late < early;
  }
  // pre-delay: 125 ms must move the first arrival by 125 ms
  const shifted = runRaw(key, impulse.subarray(0, RATE), undefined, 125);
  const shiftedMono = shifted[0].map((v, i) => 0.5 * (v + shifted[1][i]));
  const thrS = Math.max(...shiftedMono.map(Math.abs)) * 0.05;
  let firstShifted = 0;
  while (firstShifted < RATE && Math.abs(shiftedMono[firstShifted]) < thrS) firstShifted++;
  // delay memory: every DelayLine inside a fresh instance, in samples, as 16-bit words
  const probe = m.make(RATE);
  let words = 0;
  const walk = (obj, seen) => {
    if (!obj || typeof obj !== "object" || seen.has(obj)) return;
    seen.add(obj);
    if (obj instanceof DelayLine) {
      words += obj.buf.length;
      return;
    }
    for (const value of Object.values(obj)) walk(value, seen);
  };
  walk(probe, new Set());
  results.models[key] = {
    name: m.name,
    predelay_125ms_shift_ms: Number(((firstShifted - first) / RATE * 1000).toFixed(1)),
    delay_memory_kB_16bit_48k: Math.round(words * 2 / 1024),
    normGain: calibration[key],
    t60_broadband_s: Number((t60(mono) || 0).toFixed(2)),
    t60_bands_s: bands,
    first_arrival_ms: Number((first / RATE * 1000).toFixed(1)),
    echo_density: {
      "50 ms": Number(echoDensity(mono, 50).toFixed(2)),
      "100 ms": Number(echoDensity(mono, 100).toFixed(2)),
      "300 ms": Number(echoDensity(mono, 300).toFixed(2)),
    },
    lr_correlation_tail: Number((sLR / Math.sqrt(sLL * sRR)).toFixed(2)),
    longest_decay_tail_28s_vs_1s_dB: tailDb === null ? null : Number(tailDb.toFixed(1)),
    stable,
  };
  const inter = new Float32Array(len * 2);
  for (let i = 0; i < len; i++) {
    inter[2 * i] = ir[0][i];
    inter[2 * i + 1] = ir[1][i];
  }
  fs.writeFileSync(path.join(here, `ir_${key}.f32`), Buffer.from(inter.buffer));
}

fs.writeFileSync(path.join(here, "calibration.json"), JSON.stringify(calibration, null, 2));
fs.writeFileSync(path.join(here, "test_results.json"), JSON.stringify(results, null, 2));

// whole engine smoke test with the calibration: 2 s of pink noise, all models, no NaN
let ok = true;
for (const key of Object.keys(REVERB_MODELS)) {
  const engine = new ReverbEngine(RATE, calibration);
  engine.set({ model: key, level: 1 });
  const n = RATE * 2;
  const l = Float32Array.from(pinkNoise(n, 7)).map((v) => v * 0.05);
  const outL = new Float32Array(n);
  const outR = new Float32Array(n);
  for (let i = 0; i < n; i += 128) {
    engine.process(l.subarray(i, i + 128), l.subarray(i, i + 128), outL.subarray(i, i + 128), outR.subarray(i, i + 128), 128);
  }
  if (!outL.every(Number.isFinite) || !outR.every(Number.isFinite)) ok = false;
}
results.engine_smoke_test = ok ? "pass" : "FAIL";
fs.writeFileSync(path.join(here, "test_results.json"), JSON.stringify(results, null, 2));
console.log(JSON.stringify(results, null, 2));
