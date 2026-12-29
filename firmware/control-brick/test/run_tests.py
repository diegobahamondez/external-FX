"""Host tests of the control brick firmware's portable code.

    python firmware/control-brick/test/run_tests.py

Builds test/host_tests.c with logic/, fx/ and the DSP brick's dsp/ engine (zig cc from .tools, or CC=...), runs it,
writes build-host/test/report.json and test/bpm_tracking.png. Exit code 1 if a check failed.
Needs numpy and matplotlib for the plot only.
"""

import json
import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
FW = HERE.parent
REPO = FW.parent.parent
DSP = FW.parent / "dsp-brick" / "dsp"
OUT = FW / "build-host" / "test"

DSP_SOURCES = ["dsp_core.c", "fx_engine.c", "fx_reverb.c", "fx_delay.c", "fx_common.c"]


def build():
    OUT.mkdir(parents=True, exist_ok=True)
    zig = REPO / ".tools" / "zig" / "ziglang" / ("zig.exe" if os.name == "nt" else "zig")
    cc = os.environ.get("CC")
    cc_cmd = cc.split() if cc else [str(zig), "cc"]
    exe = OUT / ("host_tests.exe" if os.name == "nt" else "host_tests")
    sources = ([HERE / "host_tests.c"] + sorted((FW / "logic").glob("*.c")) + sorted((FW / "fx").glob("*.c"))
               + [DSP / s for s in DSP_SOURCES])
    cmd = cc_cmd + ["-std=gnu11", "-O2", "-Wall", "-Wextra", "-Wno-unused-function", "-DBPM_DEBUG",
                    f"-I{FW / 'logic'}", f"-I{FW / 'fx'}", f"-I{DSP}", "-o", str(exe)]
    cmd += [str(s) for s in sources] + (["-lm"] if os.name != "nt" else [])
    subprocess.run(cmd, check=True)
    return exe


def build_settings_test():
    """test/settings_test.c with src/settings.c on a simulated flash (test/stub_flash)."""
    zig = REPO / ".tools" / "zig" / "ziglang" / ("zig.exe" if os.name == "nt" else "zig")
    cc = os.environ.get("CC")
    cc_cmd = cc.split() if cc else [str(zig), "cc"]
    exe = OUT / ("settings_test.exe" if os.name == "nt" else "settings_test")
    sources = ([HERE / "settings_test.c", FW / "src" / "settings.c"] + sorted((FW / "logic").glob("*.c"))
               + sorted((FW / "fx").glob("*.c")) + [DSP / s for s in DSP_SOURCES])
    cmd = cc_cmd + ["-std=gnu11", "-O2", "-Wall", "-Wextra", "-Wno-unused-function",
                    "-DPICO_FLASH_SIZE_BYTES=65536", f"-I{HERE / 'stub_flash'}", f"-I{FW / 'src'}",
                    f"-I{FW / 'logic'}", f"-I{FW / 'fx'}", f"-I{DSP}", "-o", str(exe)]
    cmd += [str(s) for s in sources] + (["-lm"] if os.name != "nt" else [])
    subprocess.run(cmd, check=True)
    return exe


def plot(trace_csv, png):
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        return
    rows = {}
    for line in trace_csv.read_text().splitlines()[1:]:
        song, t, det, locked, tempo, true, src, q = line.split(",")
        rows.setdefault(song, []).append((float(t), float(det), int(locked), float(tempo), float(true)))
    songs = list(rows)
    cols = 3
    nrows = (len(songs) + cols - 1) // cols
    fig, axes = plt.subplots(nrows, cols, figsize=(15, 2.6 * nrows), squeeze=False)
    for ax, song in zip(axes.flat, songs):
        r = rows[song]
        t = [x[0] for x in r]
        ax.plot(t, [x[4] for x in r], color="0.6", lw=3, label="true")
        ax.plot(t, [x[3] for x in r], color="C0", lw=1.2, label="tempo (display)")
        lk = [(x[0], x[1]) for x in r if x[2]]
        ax.plot([a for a, _ in lk], [b for _, b in lk], ".", color="C1", ms=3, label="detector, locked")
        tr = r[-1][4]
        ax.set_ylim(tr * 0.9, tr * 1.1)
        ax.set_title(song, fontsize=9)
        ax.grid(alpha=0.3)
    for ax in axes.flat[len(songs):]:
        ax.axis("off")
    axes.flat[0].legend(fontsize=7, loc="lower right")
    fig.supxlabel("time from the start of the music, s")
    fig.supylabel("BPM")
    fig.tight_layout()
    fig.savefig(png, dpi=90)


def main():
    exe = build()
    trace = OUT / "bpm_trace.csv"
    run = subprocess.run([str(exe), str(trace)], capture_output=True, text=True)
    sys.stderr.write(run.stderr)
    report = json.loads(run.stdout)
    st = subprocess.run([str(build_settings_test())], capture_output=True, text=True)
    sys.stderr.write(st.stderr)
    store = json.loads(st.stdout)["settings_store"]
    report["settings_store"] = store
    report["failures"] = report.get("failures", 1) + store["failures"]
    (OUT / "report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(json.dumps(report, indent=2))
    plot(trace, HERE / "bpm_tracking.png")
    return 1 if report.get("failures", 1) else 0


if __name__ == "__main__":
    sys.exit(main())
