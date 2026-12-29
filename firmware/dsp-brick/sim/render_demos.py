"""Renders audio demos through the virtual DSP brick (board_sim.c = firmware code + board model).

    python firmware/dsp-brick/sim/render_demos.py [--send-dbu 4] [--input track.wav]

Needs numpy and the DLL built from board_sim.c and dsp/*.c (see sim/README.md). Writes WAVs to sim/demos/
(not in git) and prints, per demo: clipping in each stage, output peak, wet peak, the idle noise at the output.
"""

import argparse
import ctypes
import json
import math
import os
import wave
from pathlib import Path

import numpy as np

RATE = 48000
HERE = Path(__file__).resolve().parent
FW = HERE.parent
DLL = FW / "build-host" / "sim" / ("board_sim.dll" if os.name == "nt" else "libboard_sim.so")
DEMOS = HERE / "demos"
DBU_V = 0.7746  # 0 dBu in V rms

# fx_divisions indices (dsp/fx_table.c)
DIV = {"FREE": 0, "1/32": 1, "1/16T": 2, "1/16": 3, "1/8T": 4, "1/16D": 5, "1/8": 6, "1/4T": 7, "1/8D": 8,
       "1/4": 9, "1/2T": 10, "1/4D": 11, "1/2": 12}


def load_sim():
    lib = ctypes.CDLL(str(DLL))
    lib.sim_init.argtypes = [ctypes.c_uint32]
    lib.sim_set.argtypes = [ctypes.c_int, ctypes.c_int] + [ctypes.c_float] * 5 + [ctypes.c_int]
    lib.sim_set.restype = ctypes.c_int
    lib.sim_buffer.argtypes = [ctypes.c_int]
    lib.sim_buffer.restype = ctypes.POINTER(ctypes.c_float)
    lib.sim_stat.argtypes = [ctypes.c_int]
    lib.sim_stat.restype = ctypes.c_float
    lib.sim_set_bypass.argtypes = [ctypes.c_int]
    lib.sim_process.argtypes = [ctypes.c_int]
    lib.sim_latency_frames.restype = ctypes.c_int
    return lib


def test_signal(kind, peak=0.5):
    """Same test material as the listening page (kicad/reverb/simulation): 124 BPM loop, or single hits."""
    bpm = 124
    beat = 60 / bpm
    bars = 4 if kind == "loop" else 2
    tail = 4 if kind == "loop" else 4
    n = round((bars * 4 * beat + tail) * RATE)
    L = np.zeros(n)
    R = np.zeros(n)
    seed = [22222]

    def rnd():
        seed[0] = (seed[0] * 1664525 + 1013904223) % 2 ** 32
        return seed[0] / 2 ** 32 * 2 - 1

    def add(t0, fn, dur, pan_l=1.0, pan_r=1.0):
        s0 = round(t0 * RATE)
        m = min(round(dur * RATE), n - s0)
        v = np.array([fn(i / RATE) for i in range(m)])
        L[s0:s0 + m] += v * pan_l
        R[s0:s0 + m] += v * pan_r

    def kick(t):
        return math.sin(2 * math.pi * (45 * t + 90 * (1 - math.exp(-t * 30)) / 30)) * math.exp(-t * 7) * 0.9

    def clap():
        st = {"lp": 0.0}

        def f(t):
            env = math.exp(-((t * 1000) % 10) / 3) if t < 0.03 else math.exp(-(t - 0.03) * 22)
            w = rnd()
            st["lp"] += 0.35 * (w - st["lp"])
            return (0.6 * st["lp"] + 0.4 * (w - st["lp"])) * env * 0.55
        return f

    def hat():
        st = {"lp": 0.0}

        def f(t):
            w = rnd()
            st["lp"] += 0.6 * (w - st["lp"])
            return (w - st["lp"]) * math.exp(-t * 60) * 0.25
        return f

    def stab(freqs):
        st = {"z": 0.0}

        def f(t):
            v = sum(((fr * det * t) % 1) * 2 - 1 for fr in freqs for det in (0.997, 1.003))
            a = 1 - math.exp(-2 * math.pi * (400 + 5000 * math.exp(-t * 14)) / RATE)
            st["z"] += a * (v - st["z"])
            return st["z"] * math.exp(-t * 7) * 0.09
        return f

    chords = [[220, 261.6, 329.6, 392], [174.6, 220, 261.6, 329.6], [196, 246.9, 293.7, 349.2],
              [164.8, 207.7, 246.9, 329.6]]
    if kind == "loop":
        for bar in range(bars):
            for b in range(4):
                t = (bar * 4 + b) * beat
                add(t, kick, 0.5)
                add(t + beat / 2, hat(), 0.1, 0.7, 1)
                if b in (1, 3):
                    add(t, clap(), 0.4, 1, 0.9)
                    add(t + beat * 0.75, stab(chords[bar]), 0.6, 0.9, 1)
    else:
        add(0, clap(), 0.4)
        add(beat * 2, stab(chords[0]), 0.6)
        add(beat * 4, kick, 0.5)
        add(beat * 6, hat(), 0.1)
        add(beat * 7, lambda t: 0.8 if t < 0.0005 else 0.0, 0.01)
    k = peak / max(np.abs(L).max(), np.abs(R).max())
    return L * k, R * k


def read_wav(path):
    with wave.open(str(path)) as w:
        assert w.getsampwidth() == 2 and w.getframerate() == RATE, "16-bit 48 kHz WAV expected"
        x = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(float) / 32768
        x = x.reshape(-1, w.getnchannels())
    if x.shape[1] == 1:
        x = np.repeat(x, 2, axis=1)
    return x[:, 0], x[:, 1]


def write_wav(path, L, R):
    x = np.clip(np.stack([L, R], axis=1), -1, 1)
    with wave.open(str(path), "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes((x * 32767).astype(np.int16).tobytes())


def run(lib, L, R, setting, volts_per_fs):
    """L, R: file samples (1.0 = file full scale). Returns output in file units, plus stats."""
    lib.sim_init(12345)
    lib.sim_set_bypass(1 if setting.get("bypass") else 0)
    ok = lib.sim_set(setting.get("effect", 0), setting.get("variant", 0), *setting.get("knobs", [0.6, 0.75, 0.53, 0.0]),
                     setting.get("bpm", 0.0), DIV[setting.get("division", "FREE")])
    assert ok, setting
    # settle the coupling capacitors / fade-in with 0.3 s of silence
    n_blk = 1024
    pre = round(0.3 * RATE / n_blk) * n_blk
    total = pre + len(L)
    total += (-total) % n_blk
    xl = np.zeros(total)
    xr = np.zeros(total)
    xl[pre:pre + len(L)] = L * volts_per_fs
    xr[pre:pre + len(R)] = R * volts_per_fs
    yl = np.zeros(total)
    yr = np.zeros(total)
    wl = np.zeros(total)
    buf = [lib.sim_buffer(i) for i in range(5)]
    for pos in range(0, total, n_blk):
        if pos == pre:
            lib.sim_reset_stats()
        ctypes.memmove(buf[0], xl[pos:pos + n_blk].astype(np.float32).ctypes.data, n_blk * 4)
        ctypes.memmove(buf[1], xr[pos:pos + n_blk].astype(np.float32).ctypes.data, n_blk * 4)
        lib.sim_process(n_blk)
        yl[pos:pos + n_blk] = np.ctypeslib.as_array(buf[2], (n_blk,))
        yr[pos:pos + n_blk] = np.ctypeslib.as_array(buf[3], (n_blk,))
        wl[pos:pos + n_blk] = np.ctypeslib.as_array(buf[4], (n_blk,))
    stats = {
        "clip_stage1": int(lib.sim_stat(0)), "clip_adc": int(lib.sim_stat(1)),
        "clip_dac": int(lib.sim_stat(2)), "clip_stage2": int(lib.sim_stat(3)),
        "peak_out_dBu": round(20 * math.log10(lib.sim_stat(4) / (DBU_V * math.sqrt(2)) + 1e-12), 1),
        "peak_wet_dBu": round(20 * math.log10(lib.sim_stat(5) / (DBU_V * math.sqrt(2)) + 1e-12), 1),
        "peak_adc_dBFS": round(20 * math.log10(lib.sim_stat(6) + 1e-12), 1),
    }
    s = slice(pre, pre + len(L))
    return yl[s] / volts_per_fs, yr[s] / volts_per_fs, wl[s] / volts_per_fs, stats


DEMO_SETTINGS = [
    ("01_dry_bypass", "loop", {"bypass": True}),
    ("02_reverb_plate", "loop", {"effect": 0, "variant": 0, "knobs": [0.6, 0.75, 0.53, 0.0]}),
    ("03_reverb_hall", "loop", {"effect": 0, "variant": 1, "knobs": [0.6, 0.75, 0.55, 0.0]}),
    ("04_reverb_hall_long_predelay_1-8", "hits", {"effect": 0, "variant": 1, "knobs": [0.7, 0.6, 0.8, 0.0],
                                                  "bpm": 124.0, "division": "1/8"}),
    ("05_delay_stereo_1-8D_124bpm", "loop", {"effect": 1, "variant": 0, "knobs": [0.75, 0.6, 0.45, 0.5],
                                             "bpm": 124.0, "division": "1/8D"}),
    ("06_delay_pingpong_1-8_124bpm", "hits", {"effect": 1, "variant": 1, "knobs": [0.8, 0.7, 0.55, 0.5],
                                              "bpm": 124.0, "division": "1/8"}),
    ("07_delay_slapback_free_95ms", "loop", {"effect": 1, "variant": 0, "knobs": [0.7, 0.85, 0.15, 0.41]}),
    ("08_delay_dub_feedback_max_1-4", "hits", {"effect": 1, "variant": 0, "knobs": [0.8, 0.3, 1.0, 0.5],
                                               "bpm": 124.0, "division": "1/4"}),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--send-dbu", type=float, default=4.0,
                    help="peak level of the test material at the brick's input, dBu (default +4: a loud mixer send)")
    ap.add_argument("--input", type=Path, help="your own 16-bit 48 kHz WAV instead of the built-in loop")
    args = ap.parse_args()

    lib = load_sim()
    DEMOS.mkdir(exist_ok=True)
    # the material peaks at 0.5 of file full scale (-6 dBFS): scale so that peak = send-dbu
    peak_v = DBU_V * math.sqrt(2) * 10 ** (args.send_dbu / 20)
    volts_per_fs = peak_v / 0.5
    material = {"loop": test_signal("loop"), "hits": test_signal("hits")}
    if args.input:
        L, R = read_wav(args.input)
        k = 0.5 / max(np.abs(L).max(), np.abs(R).max())
        material = {"loop": (L * k, R * k), "hits": (L * k, R * k)}

    report = {"send_peak_dBu": args.send_dbu, "latency_frames": None, "demos": {}}
    for name, kind, setting in DEMO_SETTINGS:
        L, R = material[kind]
        yl, yr, wl, stats = run(lib, L, R, setting, volts_per_fs)
        write_wav(DEMOS / f"{name}.wav", yl, yr)
        report["demos"][name] = stats
        print(f"{name:38s} {json.dumps(stats)}")
    report["latency_frames"] = lib.sim_latency_frames()
    (DEMOS / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    return report


if __name__ == "__main__":
    main()
