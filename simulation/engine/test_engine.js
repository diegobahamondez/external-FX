const fs = require("fs");
const path = require("path");
const { EchoEngine } = require("./engine.js");

const model = JSON.parse(fs.readFileSync(path.join(__dirname, "model.json"), "utf8"));
const SR = 48000;

function settle(engine, params) {
  engine.set(params);
  engine.cur = Object.assign({}, engine.tgt);
  engine.delaySmp = engine.delayTarget;
}

function run(params, input, seconds) {
  const e = new EchoEngine(model, SR);
  settle(e, params);
  const n = Math.round(seconds * SR);
  const inL = new Float32Array(n);
  const inR = new Float32Array(n);
  input(inL, inR);
  const outL = new Float32Array(n);
  const outR = new Float32Array(n);
  const block = 128;
  for (let i = 0; i < n; i += block) {
    const m = Math.min(block, n - i);
    e.process(inL.subarray(i, i + m), inR.subarray(i, i + m), outL.subarray(i, i + m), outR.subarray(i, i + m), m);
  }
  return { outL, outR };
}

// 1) impulse responses for model comparison
const impulse = (inL, inR) => { inL[0] = 1e-3; inR[0] = 1e-3; };
const cases = {
  new_fb05_lvl1: { design: "new", xfx: 1, law: "lin", echo: 1.0, feedback: 0.5, bassKnob: 0.0, timeMs: 100, sendDbu: 0, opamp: "OPA1678" },
  new_fb08_lvl05: { design: "new", xfx: 1, law: "lin", echo: 0.5, feedback: 0.8, bassKnob: 0.0, timeMs: 100, sendDbu: 0, opamp: "OPA1678" },
  old_fb05_bl05: { design: "old", xfx: 1, law: "lin", echo: 0.5, feedback: 0.5, bassKnob: 0.0, timeMs: 100, sendDbu: 0, opamp: "TL072" },
};
for (const [name, prm] of Object.entries(cases)) {
  const { outL } = run(prm, impulse, 3.0);
  const scaled = outL.map((v) => v / 1e-3);
  fs.writeFileSync(path.join(__dirname, `ir_${name}.f32`), Buffer.from(scaled.buffer));
}

// 2) the same burst as the ngspice transient: 1 kHz, 0 dBu peak, 10..40 ms, 200 ms delay, ECHO 100 %, FB 50 %
const burst = (inL, inR) => {
  for (let i = 0; i < inL.length; i++) {
    const t = i / SR;
    const v = t > 0.01 && t < 0.04 ? Math.sin(2 * Math.PI * 1000 * t) : 0;
    inL[i] = v;
    inR[i] = v;
  }
};
const prmBurst = { design: "new", xfx: 1, law: "lin", echo: 1.0, feedback: 0.5, bassKnob: 0.0, timeMs: 200, sendDbu: 0, opamp: "OPA1678" };
const { outL } = run(prmBurst, burst, 0.9);
function peak(t0, t1) {
  let m = 0;
  for (let i = Math.round(t0 * SR); i < Math.round(t1 * SR); i++) m = Math.max(m, outL[i]);
  return 20 * Math.log10(m);
}
const res = { dry: peak(0.012, 0.04) };
for (let k = 1; k <= 3; k++) res[`repeat${k}`] = peak(0.012 + 0.2 * k, 0.05 + 0.2 * k);

// 3) Xone knob sweep on steady pink-ish noise: track level must stay flat on the new board
function noiseRun(prm) {
  let seed = 1;
  const rnd = () => ((seed = (seed * 16807) % 2147483647) / 2147483647) * 2 - 1;
  const out = {};
  for (const x of [0, 0.1, 0.25, 0.5, 0.75, 1.0]) {
    const e = new EchoEngine(model, SR);
    settle(e, Object.assign({}, prm, { xfx: x }));
    let accDry = 0, accInp = 0, accEcho = 0;
    e.onMeter = (m) => { accDry += m.dry; accInp += m.inp; accEcho += m.echo; };
    const n = SR * 3;
    const block = 128;
    const L = new Float32Array(block), R = new Float32Array(block), oL = new Float32Array(block), oR = new Float32Array(block);
    let b0 = 0;
    for (let i = 0; i < n; i += block) {
      for (let j = 0; j < block; j++) {
        b0 = 0.97 * b0 + 0.1 * rnd();
        L[j] = 0.2 * b0;
        R[j] = 0.2 * b0;
      }
      e.process(L, R, oL, oR, block);
    }
    out[x] = { trackDb: 10 * Math.log10(accDry / accInp), echoDb: 10 * Math.log10(accEcho / accInp + 1e-30) };
  }
  return out;
}
const sweep = {
  new_echo50: noiseRun({ design: "new", echo: 0.5, feedback: 0.3, bassKnob: 0.0, timeMs: 250, sendDbu: 0, opamp: "OPA1678", law: "lin" }),
  old_blend50: noiseRun({ design: "old", echo: 0.5, feedback: 0.3, bassKnob: 0.0, timeMs: 250, sendDbu: 0, opamp: "TL072", law: "lin" }),
  bread: noiseRun({ design: "bread", echo: 0.5, feedback: 0.3, bassKnob: 0.0, timeMs: 250, sendDbu: 0, opamp: "TL072", law: "lin" }),
};
fs.writeFileSync(path.join(__dirname, "test_results.json"), JSON.stringify({ burst: res, sweep }, null, 1));
console.log(JSON.stringify({ burst: res, sweep }, null, 1));
