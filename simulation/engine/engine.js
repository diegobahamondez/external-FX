// PT2399 echo + Xone:43 X:FX loop — audio engine.
// Every block is a filter fitted to ngspice AC simulations of the KiCad netlists
// (the original "echo" board, and the current "echo" schematic for the new board).
// Runs in an AudioWorklet, a ScriptProcessor, or Node (tests).

class Section {
  constructor() {
    this.b0 = 1; this.b1 = 0; this.b2 = 0; this.a1 = 0; this.a2 = 0;
    this.z1 = 0; this.z2 = 0;
  }
  // analog H(s) = (B0 + B1 s + B2 s^2) / (A0 + A1 s + A2 s^2) -> bilinear, optional prewarp frequency
  setAnalog(B, A, fs, prewarpHz) {
    let K = 2 * fs;
    if (prewarpHz && prewarpHz > 0 && prewarpHz < 0.4 * fs) {
      const w = 2 * Math.PI * prewarpHz;
      K = w / Math.tan(w / (2 * fs));
    }
    const [B0, B1, B2] = B;
    const [A0, A1, A2] = A;
    if (B2 === 0 && A2 === 0) {
      const na0 = A0 + A1 * K;
      this.b0 = (B0 + B1 * K) / na0;
      this.b1 = (B0 - B1 * K) / na0;
      this.b2 = 0;
      this.a1 = (A0 - A1 * K) / na0;
      this.a2 = 0;
      return this;
    }
    const KK = K * K;
    const na0 = A0 + A1 * K + A2 * KK;
    this.b0 = (B0 + B1 * K + B2 * KK) / na0;
    this.b1 = (2 * B0 - 2 * B2 * KK) / na0;
    this.b2 = (B0 - B1 * K + B2 * KK) / na0;
    this.a1 = (2 * A0 - 2 * A2 * KK) / na0;
    this.a2 = (A0 - A1 * K + A2 * KK) / na0;
    return this;
  }
  lp2(f0, q, fs) {
    const w = 2 * Math.PI * f0;
    return this.setAnalog([1, 0, 0], [1, 1 / (q * w), 1 / (w * w)], fs, f0);
  }
  lp1(fc, fs) {
    const w = 2 * Math.PI * fc;
    return this.setAnalog([1, 0, 0], [1, 1 / w, 0], fs, fc);
  }
  hp1(fc, fs) {
    const w = 2 * Math.PI * fc;
    return this.setAnalog([0, 1 / w, 0], [1, 1 / w, 0], fs, fc);
  }
  shelf(fz, fp, fs) {
    const wz = 2 * Math.PI * fz;
    const wp = 2 * Math.PI * fp;
    return this.setAnalog([1, 1 / wz, 0], [1, 1 / wp, 0], fs, Math.min(fz, fp));
  }
  // exact bass-cut network: C30 100n into R26 1M || (R25 1k5 + RV5 + C31 10u)
  bassCut(rFraction, fs) {
    const ca = 100e-9, cb = 10e-6, ra = 1e6;
    const rb = 1.5e3 + Math.max(rFraction * 100e3, 1);
    return this.setAnalog([0, ca * ra, ca * ra * rb * cb], [1, (ra + rb) * cb + ca * ra, ca * ra * rb * cb], fs, 0);
  }
  tick(x) {
    const y = this.b0 * x + this.z1;
    this.z1 = this.b1 * x - this.a1 * y + this.z2;
    this.z2 = this.b2 * x - this.a2 * y;
    return y;
  }
}

function interpTable(table, pos) {
  const n = table.length - 1;
  const x = Math.min(Math.max(pos, 0), 1) * n;
  const i = Math.min(Math.floor(x), n - 1);
  const t = x - i;
  return table[i] * (1 - t) + table[i + 1] * t;
}

// interpolate rows [K, f1, f2...]: K linear, frequencies in log
function interpRows(rows, pos) {
  const n = rows.length - 1;
  const x = Math.min(Math.max(pos, 0), 1) * n;
  const i = Math.min(Math.floor(x), n - 1);
  const t = x - i;
  const a = rows[i];
  const b = rows[i + 1];
  return a.map((v, k) => (k === 0 ? v * (1 - t) + b[k] * t : Math.exp(Math.log(v) * (1 - t) + Math.log(b[k]) * t)));
}

const OPAMP_MARGINS = {
  // volts each op-amp keeps from the rails: input range at the negative and at the positive rail, and output swing
  TL072: { inLow: 3.0, inHigh: 1.5, out: 1.5 },
  OPA1678: { inLow: 0.8, inHigh: 2.0, out: 0.8 },
};
// clip points in volts around the mid-rail bias, for a single supply of `rail` volts (after the input diode):
// 8.6 V on the original board (bias 4.3 V), 11.6 V on the new one (bias 5.8 V)
function opampLimits(type, rail) {
  const m = OPAMP_MARGINS[type];
  const bias = rail / 2;
  return { inLo: -(bias - m.inLow), inHi: bias - m.inHigh, out: bias - m.out };
}
const PT_LIMIT = 2.0; // PT2399 internal op-amps, volts around 2.5 V (estimate)

class EchoEngine {
  constructor(model, fs) {
    this.m = model;
    this.fs = fs;
    this.sec = {};
    for (const k of ["inHP", "bass", "lpf1", "fbHP", "t2lp2", "t2lp1", "t2hp", "t4hp", "t4sh",
                     "dLa", "dLb", "dLc", "dRa", "dRb", "dRc"]) {
      this.sec[k] = new Section();
    }
    this.buf = new Float32Array(Math.ceil(fs * 1.3));
    this.wp = 0;
    this.p = {
      design: "new", xfx: 0, law: "lin", echo: 0.5, feedback: 0.3, bassKnob: 0.0,
      timeMs: 300, sendDbu: 6, opamp: "OPA1678", master: 1.0,
    };
    this.cur = null;
    this.tgt = {};
    this.delaySmp = this.p.timeMs * 1e-3 * fs;
    this.meterEvery = Math.round(fs * 0.1);
    this.meterCount = 0;
    this.acc = { inp: 0, dry: 0, echo: 0, tot: 0, n: 0 };
    this.clips = { input: 0, pt: 0, output: 0, digital: 0 };
    this.onMeter = null;
    // beat click (test signal injected into the send, like a hi-hat on the beat)
    this.clickPos = 0;
    this.clickEnv = 0;
    this.clickPh = 0;
    this.beatCount = 0;
    this.clickDecay = Math.exp(-1 / (0.006 * fs));
    this.update();
    this.cur = Object.assign({}, this.tgt);
  }

  set(params) {
    Object.assign(this.p, params);
    this.update();
  }

  bassFraction() {
    // RV5 is a 100k "A" (log) pot used as a variable resistor; knob right = more bass cut
    const k = 1 - this.p.bassKnob;
    return (Math.pow(10, 2 * k) - 1) / 99;
  }

  bassCutHz() {
    return 1 / (2 * Math.PI * 100e-9 * (1.5e3 + this.bassFraction() * 100e3));
  }

  update() {
    const fs = this.fs;
    const p = this.p;
    const bread = p.design === "bread";
    const D = this.m.designs[bread ? "old" : p.design];
    const T1 = D.T1 || this.m.T1;
    const s = this.sec;
    s.inHP.hp1(T1.fa, fs);
    s.bass.bassCut(this.bassFraction(), fs);
    s.lpf1.lp2(T1.f1, T1.q1, fs);
    s.fbHP.hp1(D.T3.fh, fs);
    s.t2lp2.lp2(D.T2.f2, D.T2.q2, fs);
    s.t2lp1.lp1(D.T2.fp, fs);
    s.t2hp.hp1(D.T2.fh, fs);
    const t4 = interpRows(D.T4.params_vs_rv4, bread ? 1.0 : p.echo);
    s.t4hp.hp1(t4[1], fs);
    s.t4sh.shelf(t4[2], t4[3], fs);
    const dry = interpRows(D.dry.params_vs_rv4, bread ? 0.0 : p.echo);
    s.dLa.hp1(dry[1], fs); s.dLb.hp1(dry[2], fs); s.dLc.shelf(dry[3], dry[4], fs);
    s.dRa.hp1(dry[1], fs); s.dRb.hp1(dry[2], fs); s.dRc.shelf(dry[3], dry[4], fs);
    const x = p.xfx;
    const lawLin = p.law === "lin";
    this.tgt = {
      a: lawLin ? 1 - x : Math.cos(x * Math.PI / 2),
      b: lawLin ? x : Math.sin(x * Math.PI / 2),
      K1: T1.K,
      K2: D.T2.K * interpTable(D.T2.scale_vs_rv2, p.feedback) / -1.5,
      K3: interpTable(D.T3.K_vs_rv2, p.feedback),
      K4: t4[0],
      Kd: bread ? 0 : dry[0],
      Kx: bread || !D.dry.cross_vs_rv4 ? 0 : interpTable(D.dry.cross_vs_rv4, p.echo),
    };
    // new board: each output's dry signal comes straight from its own input (R29 / R27), not from the mono buffer
    this.dryFromInputs = !bread && D.dry.source === "inputs";
    this.vfs = Math.pow(10, p.sendDbu / 20) * 0.7746 * Math.SQRT2;
    this.lim = opampLimits(p.opamp, D.rail || 8.6);
    this.delayTarget = Math.min(Math.max(p.timeMs, 20), 1000) * 1e-3 * fs;
  }

  process(inL, inR, outL, outR, n) {
    const s = this.sec;
    const c = this.cur;
    const t = this.tgt;
    const sm = 1 - Math.exp(-1 / (0.015 * this.fs));
    const dsm = 1 / (0.12 * this.fs);
    const vfs = this.vfs;
    const lim = this.lim;
    const outLim = lim.out * (10 / 10.47);
    const stereo = this.dryFromInputs;
    const buf = this.buf;
    const N = buf.length;
    for (let i = 0; i < n; i++) {
      for (const k in t) {
        c[k] += (t[k] - c[k]) * sm;
      }
      this.delaySmp += (this.delayTarget - this.delaySmp) * dsm;

      let clk = 0;
      if (this.p.clickOn) {
        this.clickPos += 1;
        const period = this.fs * 60 / Math.max(30, this.p.bpm || 120);
        if (this.clickPos >= period) {
          this.clickPos -= period;
          this.clickEnv = this.beatCount % 4 === 0 ? 0.7 : 0.4;
          this.beatCount++;
          this.clickPh = 0;
        }
      }
      if (this.clickEnv > 1e-4) {
        clk = this.clickEnv * Math.sin(this.clickPh);
        this.clickPh += 2 * Math.PI * 1800 / this.fs;
        this.clickEnv *= this.clickDecay;
      }
      const xL = (inL[i] + clk) * vfs;
      const xR = (inR[i] + clk) * vfs;
      let sendL = c.b * xL;
      let sendR = c.b * xR;

      // U3B input buffer sees the mono sum (x 0.952)
      let u = 0.952 * 0.5 * (sendL + sendR);
      if (u > lim.inHi) { u = lim.inHi; this.clips.input++; }
      else if (u < lim.inLo) { u = lim.inLo; this.clips.input++; }
      const mono = u / 0.952;

      // delay read (linear interpolation)
      let rp = this.wp - this.delaySmp;
      while (rp < 0) rp += N;
      const i0 = Math.floor(rp);
      const fr = rp - i0;
      const d = buf[i0 % N] * (1 - fr) + buf[(i0 + 1) % N] * fr;

      // PT2399 output filter (LPF2) and wet node
      let l2 = -1.5 * s.t2lp2.tick(d);
      if (l2 > PT_LIMIT) { l2 = PT_LIMIT; this.clips.pt++; }
      else if (l2 < -PT_LIMIT) { l2 = -PT_LIMIT; this.clips.pt++; }
      const wet = c.K2 * s.t2hp.tick(s.t2lp1.tick(l2));

      // input filter (LPF1) with feedback injection
      const inBranch = c.K1 * s.bass.tick(s.inHP.tick(mono));
      const fbBranch = c.K3 * s.fbHP.tick(wet);
      let v = s.lpf1.tick(inBranch + fbBranch);
      if (v > PT_LIMIT) { v = PT_LIMIT; this.clips.pt++; }
      else if (v < -PT_LIMIT) { v = -PT_LIMIT; this.clips.pt++; }
      buf[this.wp] = v;
      this.wp = (this.wp + 1) % N;

      // return = dry path + echo path, output amps U6
      const echoRet = c.K4 * s.t4sh.tick(s.t4hp.tick(wet));
      let dryL, dryR;
      if (stereo) {
        // Kx: the little of the other channel that crosses over through the ECHO LVL wiper (R30 / R28)
        const fL = s.dLc.tick(s.dLb.tick(s.dLa.tick(sendL)));
        const fR = s.dRc.tick(s.dRb.tick(s.dRa.tick(sendR)));
        dryL = c.Kd * fL + c.Kx * fR;
        dryR = c.Kd * fR + c.Kx * fL;
      } else {
        dryL = c.Kd * s.dLc.tick(s.dLb.tick(s.dLa.tick(mono)));
        dryR = dryL;
        s.dRa.tick(0);
      }
      let retL = dryL + echoRet;
      let retR = dryR + echoRet;
      if (retL > outLim) { retL = outLim; this.clips.output++; } else if (retL < -outLim) { retL = -outLim; this.clips.output++; }
      if (retR > outLim) { retR = outLim; this.clips.output++; } else if (retR < -outLim) { retR = -outLim; this.clips.output++; }

      // Xone mix bus: direct part + return
      const mixL = c.a * xL + retL;
      const mixR = c.a * xR + retR;
      let oL = mixL / vfs * this.p.master;
      let oR = mixR / vfs * this.p.master;
      if (oL > 1 || oL < -1 || oR > 1 || oR < -1) this.clips.digital++;
      outL[i] = Math.max(-1, Math.min(1, oL));
      outR[i] = Math.max(-1, Math.min(1, oR));

      // meters (track part vs echo part, relative to the untouched input)
      const a = this.acc;
      a.inp += xL * xL + xR * xR;
      const trL = c.a * xL + dryL;
      const trR = c.a * xR + dryR;
      a.dry += trL * trL + trR * trR;
      a.echo += 2 * echoRet * echoRet;
      a.tot += mixL * mixL + mixR * mixR;
      a.n++;
      if (++this.meterCount >= this.meterEvery) {
        this.meterCount = 0;
        if (this.onMeter) {
          this.onMeter({ inp: a.inp, dry: a.dry, echo: a.echo, tot: a.tot, clips: Object.assign({}, this.clips),
                         delayMs: this.delaySmp / this.fs * 1000 });
        }
        a.inp = a.dry = a.echo = a.tot = 0;
        a.n = 0;
        this.clips = { input: 0, pt: 0, output: 0, digital: 0 };
      }
    }
  }
}

if (typeof module !== "undefined") {
  module.exports = { EchoEngine, Section };
}
