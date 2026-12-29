"""Host test of the DSP brick's audio code against the listening-test engine.

    python firmware/dsp-brick/test/analyse.py

Needs: a C compiler (zig cc, gcc or clang; set CC, default: the zig in .tools), node, numpy, scipy, matplotlib.
1. builds test/host_fx.c with the firmware's dsp/ sources and runs it (report.json, raw outputs)
2. runs the same input through kicad/reverb/simulation/engine/engine.js (decay_js.js)
3. compares the decay after interrupted pink noise, per octave band, and draws test/decay_comparison.png
"""

import json
import os
import subprocess
import sys
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from scipy.signal import butter, sosfilt

RATE = 48000
HERE = Path(__file__).resolve().parent
FW = HERE.parent
REPO = FW.parent.parent
OUT = FW / "build-host" / "test"


def build_and_run():
    OUT.mkdir(parents=True, exist_ok=True)
    default_zig = REPO / ".tools" / "zig" / "ziglang" / ("zig.exe" if os.name == "nt" else "zig")
    cc = os.environ.get("CC")
    cc_cmd = cc.split() if cc else [str(default_zig), "cc"]
    exe = OUT / ("host_fx.exe" if os.name == "nt" else "host_fx")
    sources = [HERE / "host_fx.c"] + sorted((FW / "dsp").glob("*.c"))
    subprocess.run(cc_cmd + ["-std=gnu11", "-O2", "-Wall", "-Wextra", "-o", str(exe)] + [str(s) for s in sources]
                   + ["-lm"] * (os.name != "nt"), check=True)
    report = subprocess.run([str(exe), str(OUT)], check=True, capture_output=True, text=True).stdout
    (OUT / "report.json").write_text(report, encoding="utf-8")
    subprocess.run(["node", str(HERE / "decay_js.js"), str(OUT)], check=True, capture_output=True)
    return json.loads(report)


def mono(path):
    x = np.fromfile(path, dtype=np.float32).reshape(-1, 2).astype(float)
    return 0.5 * (x[:, 0] + x[:, 1])


def octave(x, f0):
    sos = butter(3, [f0 / np.sqrt(2), f0 * np.sqrt(2)], btype="band", fs=RATE, output="sos")
    return sosfilt(sos, x)


def decay(x, stop_s=4.0, win_ms=20):
    """Envelope (dB re the steady state before the stop) and T60 from the -5 .. -25 dB slope."""
    n = int(win_ms * 1e-3 * RATE)
    env = 10 * np.log10(np.maximum(np.convolve(x ** 2, np.ones(n) / n, mode="same"), 1e-20))
    env -= np.mean(env[int(2.5 * RATE):int(3.8 * RATE)])
    t = np.arange(len(env)) / RATE - stop_s
    after = t >= 0
    e, tt = env[after], t[after]
    i5, i25 = np.argmax(e <= -5), np.argmax(e <= -25)
    t60 = -60 / np.polyfit(tt[i5:i25], e[i5:i25], 1)[0] if i25 > i5 else None
    return t, env, t60


def main():
    report = build_and_run()
    print(json.dumps(report, indent=2))
    fig, axes = plt.subplots(2, 2, figsize=(12, 7), sharex=True, sharey=True)
    rows = []
    for col, model in enumerate(["plate", "hall"]):
        for name, file, style in [("JS engine (float)", f"js_decay_{model}.f32", "-"),
                                  ("RP2040 firmware (fixed point)", f"fixed_decay_{model}.f32", "--")]:
            x = mono(OUT / file)
            t60s = []
            for f0 in (250, 1000, 4000):
                t, env, t60 = decay(octave(x, f0))
                t60s.append(t60)
                if f0 in (250, 4000):
                    ax = axes[0 if f0 == 250 else 1, col]
                    ax.plot(t, env, style, lw=1, label=name)
                    ax.set_title(f"{model.capitalize()}, {f0} Hz octave: decay after the music stops")
            floor = 10 * np.log10(np.mean(x[int(10 * RATE):] ** 2) + 1e-30)
            rows.append((model, name, t60s, floor))
    for ax in axes.flat:
        ax.set_xlim(-0.5, 8)
        ax.set_ylim(-100, 5)
        ax.grid(alpha=0.3)
    for ax in axes[1]:
        ax.set_xlabel("time after the noise stops (s)")
    for ax in axes[:, 0]:
        ax.set_ylabel("dB re steady state")
    axes[0, 0].legend(fontsize=8)
    fig.suptitle("Default settings, pink noise at -12 dBFS peak, codec noise -95 dBFS at the input")
    fig.tight_layout()
    fig.savefig(HERE / "decay_comparison.png", dpi=105)
    print("\nT60 per octave (s): 250 Hz / 1 kHz / 4 kHz, and the idle floor")
    for model, name, t60s, floor in rows:
        print(f"  {model:5s} {name:30s} {' / '.join(f'{v:.2f}' for v in t60s)}   floor {floor:.1f} dBFS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
