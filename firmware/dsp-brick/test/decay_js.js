// node decay_js.js <dir>
// Runs <dir>/decay_input.f32 (mono, 48 kHz, written by host_fx) through the listening test's float engine
// (kicad/reverb/simulation/engine/engine.js), raw reverb x calibration gain, default decay, as test_engine.js.
// Writes <dir>/js_decay_plate.f32 and js_decay_hall.f32 (stereo interleaved).

const fs = require("fs");
const path = require("path");
const engineDir = path.join(__dirname, "..", "..", "..", "kicad", "reverb", "simulation", "engine");
const { REVERB_MODELS } = require(path.join(engineDir, "engine.js"));
const calibration = JSON.parse(fs.readFileSync(path.join(engineDir, "calibration.json"), "utf8"));

const dir = process.argv[2] || ".";
const buf = fs.readFileSync(path.join(dir, "decay_input.f32"));
const input = new Float32Array(buf.buffer, buf.byteOffset, buf.length / 4);

for (const key of ["plate", "hall"]) {
  const model = REVERB_MODELS[key];
  const reverb = model.make(48000);
  reverb.setDecay(model.decay.def);
  reverb.setPreDelay(0);
  const out = new Float32Array(input.length * 2);
  const o = new Float64Array(2);
  for (let i = 0; i < input.length; i++) {
    reverb.process(input[i], o);
    out[2 * i] = o[0] * calibration[key];
    out[2 * i + 1] = o[1] * calibration[key];
  }
  fs.writeFileSync(path.join(dir, `js_decay_${key}.f32`), Buffer.from(out.buffer));
}
console.log("ok");
