"""Checks that core 1 never runs code from flash (core 0 erases flash for the settings while it runs).

    python firmware/control-brick/tools/check_ram.py firmware/control-brick/build/control_brick.elf

Disassembles the ELF (arm-none-eabi-objdump from .tools or PATH), follows every direct branch from the audio
interrupt and from the effects' apply / process functions (reached through function pointers), and fails if a
reachable function lives in flash (0x10000000-0x11ffffff). Literal-pool words that point into flash are listed as
warnings: a RAM function reading a constant table from flash would stall the same way.
"""

import re
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
ROOTS = [
    "audio_dma_irq",
    "fx_engine_process",
    "transport_begin_block",
    "delay_apply", "delay_process",
    "reverb_apply", "reverb_process",
    "filter_apply", "filter_process",
    "repeat_apply", "repeat_process",
]


def objdump():
    tools = REPO / ".tools"
    for d in tools.glob("arm-gnu-toolchain-*"):
        exe = d / "bin" / "arm-none-eabi-objdump.exe"
        if exe.exists():
            return str(exe)
    return "arm-none-eabi-objdump"


def in_flash(addr):
    return 0x10000000 <= addr < 0x12000000


def main(elf):
    text = subprocess.run([objdump(), "-d", "--no-show-raw-insn", elf], capture_output=True, text=True,
                          check=True).stdout
    funcs = {}
    current = None
    head = re.compile(r"^([0-9a-f]{8}) <([^>]+)>:")
    for line in text.splitlines():
        m = head.match(line)
        if m:
            current = m.group(2)
            funcs[current] = {"addr": int(m.group(1), 16), "lines": []}
        elif current:
            funcs[current]["lines"].append(line)

    branch = re.compile(r"\s(?:bl|blx|b|b\.w|b\.n|beq\.w|bne\.w|bl\.w)\s+[0-9a-f]+ <([^>+]+)(?:\+0x[0-9a-f]+)?>")
    word = re.compile(r"\.word\s+0x([0-9a-f]{8})")
    seen, todo = set(), [r for r in ROOTS if r in funcs]
    missing = [r for r in ROOTS if r not in funcs]
    bad, warnings = [], []
    while todo:
        f = todo.pop()
        if f in seen:
            continue
        seen.add(f)
        info = funcs[f]
        if in_flash(info["addr"]):
            bad.append(f"{f} at 0x{info['addr']:08x}")
        for line in info["lines"]:
            for target in branch.findall(line):
                if target in funcs and target not in seen and target != f:
                    todo.append(target)
            for w in word.findall(line):
                v = int(w, 16)
                if in_flash(v):
                    warnings.append(f"{f}: literal 0x{v:08x}")
    print(f"core 1 call graph: {len(seen)} functions from {len(ROOTS) - len(missing)} roots")
    if missing:
        print("roots not found (inlined or renamed):", ", ".join(missing))
    for w in sorted(set(warnings)):
        print("warning:", w)
    if bad:
        print("IN FLASH:", *bad, sep="\n  ")
        return 1
    print("all in RAM")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
