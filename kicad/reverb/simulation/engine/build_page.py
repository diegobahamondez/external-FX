"""Builds ../reverb_listening_test.html (reverb board, RP2040 + ES8388) from page_template.html and the engine's outputs.

Run after test_engine.js:  node test_engine.js  then  python build_page.py
Also writes ../reverb_impulse_responses.png (first 400 ms and spectrogram of each algorithm).
"""

import json
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
RATE = 48000
MODELS = ["plate", "hall"]


def load_ir(key):
    data = np.fromfile(HERE / f"ir_{key}.f32", dtype=np.float32)
    return data.reshape(-1, 2)


def envelope_db(ir, step_s=0.01, length_s=4.0):
    energy = (ir.astype(np.float64) ** 2).sum(axis=1)
    step = int(RATE * step_s)
    count = int(length_s / step_s)
    frames = energy[: step * count].reshape(count, step).sum(axis=1)
    return [round(float(v), 1) for v in 10 * np.log10(frames / frames.max() + 1e-12)]


def build_page():
    template = (HERE / "page_template.html").read_text(encoding="utf-8")
    engine = (HERE / "engine.js").read_text(encoding="utf-8")
    calibration = (HERE / "calibration.json").read_text(encoding="utf-8")
    results = (HERE / "test_results.json").read_text(encoding="utf-8")
    envelopes = {key: envelope_db(load_ir(key)) for key in MODELS}
    page = (
        template.replace("/*ENGINE*/", engine)
        .replace("/*CALIBRATION*/", calibration)
        .replace("/*RESULTS*/", results)
        .replace("/*IRS*/", json.dumps(envelopes, separators=(",", ":")))
    )
    out = HERE.parent / "reverb_listening_test.html"
    out.write_text(page, encoding="utf-8")
    return out


def plot():
    import matplotlib

    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from scipy import signal

    results = json.loads((HERE / "test_results.json").read_text(encoding="utf-8"))
    fig, axes = plt.subplots(len(MODELS), 2, figsize=(13, 2.6 * len(MODELS)), gridspec_kw={"width_ratios": [1, 1.3]})
    for row, key in enumerate(MODELS):
        ir = load_ir(key)
        mono = ir.mean(axis=1)
        name = results["models"][key]["name"]
        t60 = results["models"][key]["t60_bands_s"]
        # left: first 400 ms waveform energy (reflections), right: spectrogram 0-4 s
        ax = axes[row, 0]
        n = int(0.4 * RATE)
        seg = mono[:n]
        db = 20 * np.log10(np.abs(seg) / (np.abs(mono).max() + 1e-12) + 1e-9)
        ax.plot(np.arange(n) / RATE * 1000, db, lw=0.4, color="#2a7f75")
        ax.set_ylim(-70, 0)
        ax.set_xlim(0, 400)
        ax.set_ylabel("dB")
        ax.set_title(f"{name}: first 400 ms", fontsize=10)
        if row == len(MODELS) - 1:
            ax.set_xlabel("ms")
        ax = axes[row, 1]
        f, t, s = signal.spectrogram(mono[: 4 * RATE], RATE, nperseg=1024, noverlap=768)
        s_db = 10 * np.log10(s / s.max() + 1e-12)
        ax.pcolormesh(t, f / 1000, s_db, vmin=-90, vmax=0, shading="auto", cmap="magma")
        ax.set_ylim(0, 20)
        ax.set_ylabel("kHz")
        ax.set_title(f"spectrogram, T60 250 Hz / 1 kHz / 4 kHz = {' / '.join(str(v) for v in t60.values())} s", fontsize=10)
        if row == len(MODELS) - 1:
            ax.set_xlabel("s")
    fig.tight_layout()
    out = HERE.parent / "reverb_impulse_responses.png"
    fig.savefig(out, dpi=110)
    return out


if __name__ == "__main__":
    print(build_page())
    print(plot())
