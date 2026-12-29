"""Renders the control brick's screens with the firmware's own drawing code and writes test/ui_*.png.

    python firmware/control-brick/test/ui_preview.py

Builds test/ui_preview.c with src/ui.c, src/gfx.c, src/fonts.c, src/master.c, logic/ and the effects (zig cc from
.tools, or CC=...), runs it and converts its RGB565 frames to PNG (needs Pillow). The display, bus and actions are
stubbed; colours are as the panel would get them (gamma and the IPS panel's look not modelled).
"""

import os
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
FW = HERE.parent
REPO = FW.parent.parent
DSP = FW.parent / "dsp-brick" / "dsp"
OUT = FW / "build-host" / "ui"
NAMES = ["ui_home", "ui_popup", "ui_no_end_cap", "ui_menu", "ui_menu_master", "ui_division"]


def main():
    from PIL import Image

    OUT.mkdir(parents=True, exist_ok=True)
    stub = OUT / "stub" / "pico"
    stub.mkdir(parents=True, exist_ok=True)
    (stub / "time.h").write_text("#pragma once\n#include <stdint.h>\nstatic inline void sleep_ms(uint32_t ms) { (void)ms; }\n")
    zig = REPO / ".tools" / "zig" / "ziglang" / ("zig.exe" if os.name == "nt" else "zig")
    cc = os.environ.get("CC")
    cc_cmd = cc.split() if cc else [str(zig), "cc"]
    exe = OUT / ("ui_preview.exe" if os.name == "nt" else "ui_preview")
    sources = ([HERE / "ui_preview.c"] + [FW / "src" / n for n in ("ui.c", "gfx.c", "fonts.c", "master.c")]
               + sorted((FW / "logic").glob("*.c")) + sorted((FW / "fx").glob("*.c"))
               + [DSP / n for n in ("dsp_core.c", "fx_engine.c", "fx_reverb.c", "fx_delay.c", "fx_common.c")])
    subprocess.run(cc_cmd + ["-std=gnu11", "-O1", "-DFW_VERSION_MAJOR=0", "-DFW_VERSION_MINOR=1",
                             f"-I{OUT / 'stub'}", f"-I{FW / 'src'}", f"-I{FW / 'logic'}", f"-I{FW / 'fx'}", f"-I{DSP}",
                             "-o", str(exe)] + [str(s) for s in sources] + (["-lm"] if os.name != "nt" else []),
                   check=True)
    subprocess.run([str(exe), str(OUT)], check=True)
    for name in NAMES:
        raw = (OUT / f"{name}.rgb565").read_bytes()
        img = Image.new("RGB", (320, 240))
        px = []
        for i in range(0, len(raw), 2):
            v = raw[i] | (raw[i + 1] << 8)
            r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31
            px.append((r * 255 // 31, g * 255 // 63, b * 255 // 31))
        img.putdata(px)
        img.resize((640, 480), Image.NEAREST).save(HERE / f"{name}.png")
        print(HERE / f"{name}.png")


if __name__ == "__main__":
    sys.exit(main())
