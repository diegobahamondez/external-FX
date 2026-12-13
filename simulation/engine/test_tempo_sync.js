
const { EchoEngine } = require('./engine.js');
const fs = 48000;
const html = require('fs').readFileSync(process.argv[2], 'utf8');
const MODEL = JSON.parse(html.match(/const MODEL = (\{.*?\});\r?\n/s)[1]);
const e = new EchoEngine(MODEL, fs);
const bpm = 120, div = 0.125, want = 60000 / bpm * div;
e.set({ design: 'new', xfx: 1.0, echo: 1.0, feedback: 0.0, timeMs: want, clickOn: true, bpm, master: 1, sendDbu: 0 });
const n = fs * 3;
const inL = new Float32Array(n), inR = new Float32Array(n), oL = new Float32Array(n), oR = new Float32Array(n);
for (let i = 0; i < n; i += 128) e.process(inL.subarray(i, i + 128), inR.subarray(i, i + 128), oL.subarray(i, i + 128), oR.subarray(i, i + 128), 128);
// envelope peaks after the beat at t = 2.0 s (4th beat, after delay smoothing settled)
const beat = Math.round(fs * 60 / bpm);
const t0 = 4 * beat;
const env = [];
for (let k = 0; k < Math.round(fs * 0.2); k += 48) {
  let m = 0;
  for (let j = 0; j < 48; j++) m = Math.max(m, Math.abs(oL[t0 + k + j]));
  env.push([+(k / fs * 1000).toFixed(1), +m.toFixed(3)]);
}
const peaks = env.filter((p, i) => i > 0 && i < env.length - 1 && p[1] > env[i - 1][1] && p[1] >= env[i + 1][1] && p[1] > 0.05);
console.log(JSON.stringify({ wantMs: want, beatSamples: beat, peaks, nan: oL.some(Number.isNaN) }));
