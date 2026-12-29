"""Builds the virtual DSP brick (board_sim.c + the firmware's dsp/ code):

  - build-host/sim/board_sim.dll (or .so): used by render_demos.py
  - build-host/sim/board_sim.wasm, embedded into sim/firmware_listening_test.html (self-contained page)

    python firmware/dsp-brick/sim/build_sim.py

Compiler: zig (in .tools/zig, or ZIG=path). Any clang with a wasm32-wasi sysroot works for the page as well.
"""

import base64
import datetime
import os
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
FW = HERE.parent
REPO = FW.parent.parent
OUT = FW / "build-host" / "sim"
ZIG = os.environ.get("ZIG", str(REPO / ".tools" / "zig" / "ziglang" / ("zig.exe" if os.name == "nt" else "zig")))
EXPORTS = ["sim_init", "sim_set", "sim_process", "sim_buffer", "sim_stat", "sim_reset_stats", "sim_set_bypass",
           "sim_set_codec_delay", "sim_latency_frames"]


def sources():
    return [str(HERE / "board_sim.c")] + [str(p) for p in sorted((FW / "dsp").glob("*.c"))]


def build_native():
    lib = OUT / ("board_sim.dll" if os.name == "nt" else "libboard_sim.so")
    subprocess.run([ZIG, "cc", "-shared", "-O2", "-std=gnu11", "-o", str(lib)] + sources(), check=True)
    return lib


def build_wasm():
    wasm = OUT / "board_sim.wasm"
    subprocess.run([ZIG, "cc", "-target", "wasm32-wasi", "-O2", "-std=gnu11", "-mexec-model=reactor", "-g0",
                    "-Wl,--strip-all", "-o", str(wasm)] + sources() + [f"-Wl,--export={e}" for e in EXPORTS],
                   check=True)
    return wasm


def build_page(wasm):
    template = (HERE / "page_template.html").read_text(encoding="utf-8")
    listening = (REPO / "kicad" / "reverb" / "simulation" / "engine" / "page_template.html").read_text(encoding="utf-8")
    test_js = listening[listening.index("function renderTest("):listening.index("// ---------- audio ----------")].rstrip()
    page = (template.replace("/*WASM_B64*/", base64.b64encode(wasm.read_bytes()).decode())
            .replace("/*TEST_JS*/", test_js)
            .replace("<!--BUILD_DATE-->", datetime.date.today().isoformat()))
    out = HERE / "firmware_listening_test.html"
    out.write_text(page, encoding="utf-8")
    return out


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    print(build_native())
    print(build_page(build_wasm()))
