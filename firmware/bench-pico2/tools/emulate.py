"""Estimate the Pico 2 benchmark without a Pico 2: run the compiled DSP code in an instruction emulator.

Usage (from the repository root, after building build-emu, see README.md):
    python firmware/bench-pico2/tools/emulate.py

What it does:
- Loads firmware/bench-pico2/build-emu/bench_pico2.elf (the benchmark built with BENCH_EMU=ON: same audio code,
  double maths without the RP2350's DCP coprocessor, which the emulator does not model) into Unicorn as a
  Cortex-M33.
- Runs the DSP brick's own init, fx_engine_load() and fx_engine_set_controls(), warms each effect up for 1 s of
  audio (1500 blocks of 32 frames, white noise about -12 dBFS), then traces 100 blocks.
- Counts every executed instruction (and whether each branch was taken) and converts the count to cycles with the
  Cortex-M33 instruction timings: a LOW estimate (loads pipelined, branches cheap) and a HIGH one (every load 2
  cycles, branch refill 3, IT blocks not folded).

What it does not model: SRAM bus contention from the other core or DMA, interrupts (I2S DMA), wait states. All the
audio code runs from SRAM. Treat the result as +-25 % until the real benchmark runs on a chip.

Needs: unicorn (pip install --target .tools/pylib unicorn) and the Arm toolchain in .tools (objdump, nm).
"""

import math
import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / ".tools" / "pylib"))
from unicorn import UC_ARCH_ARM, UC_HOOK_BLOCK, UC_HOOK_MEM_READ, UC_MODE_MCLASS, UC_MODE_THUMB, Uc  # noqa: E402
from unicorn import arm_const  # noqa: E402
from unicorn.arm_const import UC_ARM_REG_LR, UC_ARM_REG_PC, UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3, UC_ARM_REG_SP  # noqa: E402,E501

BUILD = ROOT / "firmware" / "bench-pico2" / "build-emu"
ELF = BUILD / "bench_pico2.elf"
TOOLBIN = next((ROOT / ".tools").glob("arm-gnu-toolchain-*")) / "bin"

FLASH, RAM, SIO, STOP = 0x10000000, 0x20000000, 0xD0000000, 0x0F000000
CTL, RX, TX = 0x20050000, 0x20050100, 0x20050200   # free RAM above the program's data (bss ends at 0x200432f4)
BLOCK, RATE, CLOCK = 32, 48000, 150e6
WARM_BLOCKS, MEASURE_BLOCKS = 1500, 100
CASES = [("reverb plate", 0, 0), ("reverb hall", 0, 1), ("delay stereo", 1, 0), ("delay ping-pong", 1, 1)]
KNOBS = (1.0, 0.5, 1.0, 1.0)   # LEVEL, TONE, DECAY / FEEDBACK, PRE-DELAY / TIME: the heaviest settings, as main.c


def tool(name, *args):
    return subprocess.run([str(TOOLBIN / f"arm-none-eabi-{name}.exe"), *args], capture_output=True, text=True,
                          check=True).stdout


def load_symbols():
    syms = {}
    for line in tool("nm", "-C", str(ELF)).splitlines():
        parts = line.split()
        if len(parts) == 3:
            syms.setdefault(parts[2], []).append(int(parts[0], 16))
    return syms


def load_disassembly():
    dis, func_of = {}, {}
    text = tool("objdump", "-d", "--no-show-raw-insn", str(ELF))
    text += tool("objdump", "-D", "-j", ".data", "--no-show-raw-insn", str(ELF))  # RAM functions (time_critical)
    current = None
    for line in text.splitlines():
        m = re.match(r"^([0-9a-f]{8}) <(.+)>:", line)
        if m:
            current = m.group(2)
            continue
        m = re.match(r"^\s*([0-9a-f]+):\s+(\S+)\s*(.*)$", line)
        if m:
            a = int(m.group(1), 16)
            dis[a] = (m.group(2), m.group(3))
            func_of[a] = current
    return dis, func_of


def new_cpu(elf):
    mu = Uc(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS)
    mu.ctl_set_cpu_model(arm_const.UC_CPU_ARM_CORTEX_M33)
    for base, size in ((FLASH, 0x01000000), (RAM, 0x00100000), (SIO, 0x1000), (STOP, 0x1000)):
        mu.mem_map(base, size)
    phoff, = struct.unpack_from("<I", elf, 0x1C)
    phentsize, phnum = struct.unpack_from("<HH", elf, 0x2A)
    for i in range(phnum):
        p_type, off, vaddr, _paddr, filesz, _memsz, _flags, _align = struct.unpack_from("<8I", elf, phoff + i * phentsize)
        if p_type == 1 and filesz:
            mu.mem_write(vaddr, elf[off:off + filesz])   # run addresses, as crt0 copies .data / time_critical

    def sio_read(uc, access, address, size, value, data):
        if 0xD0000100 <= address < 0xD0000180:      # hardware spinlock: a read claims it
            uc.mem_write(address, struct.pack("<I", 1))
    mu.hook_add(UC_HOOK_MEM_READ, sio_read, begin=SIO, end=SIO + 0xFFF)
    return mu


def call(mu, addr, *args):
    for reg, val in zip((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3), args):
        mu.reg_write(reg, val & 0xFFFFFFFF)
    mu.reg_write(UC_ARM_REG_SP, 0x20081F00)
    mu.reg_write(UC_ARM_REG_LR, STOP | 1)
    mu.emu_start(addr | 1, STOP)
    return mu.reg_read(UC_ARM_REG_R0)


class Noise:
    def __init__(self):
        self.state = 12345

    def block(self):
        words = []
        for _ in range(BLOCK):
            pair = []
            for _ in range(2):
                self.state = (self.state * 1664525 + 1013904223) & 0xFFFFFFFF
                signed = self.state - (1 << 32) if self.state & 0x80000000 else self.state
                pair.append((signed >> 19) & 0xFFFF)
            words.append((pair[0] << 16) | pair[1])
        return struct.pack(f"<{BLOCK}I", *words)


def measure(elf, syms, dis, next_addr, effect, variant):
    f = lambda name: syms[name][0]  # noqa: E731
    arena = min(syms["arena"])          # main.c's 176 kB arena (the other "arena" is fx_engine's struct)
    noise = Noise()
    mu = new_cpu(elf)
    rec = {"on": False, "seq": []}
    # the hook must exist before anything runs: Unicorn does not re-instrument blocks it already translated
    mu.hook_add(UC_HOOK_BLOCK, lambda uc, a, s, d: rec["seq"].append((a, s)) if rec["on"] else None)
    call(mu, f("dsp_tables_init"))
    call(mu, f("fx_engine_init"), arena, 90112)
    mu.mem_write(CTL, struct.pack("<5fBBxx", *KNOBS, 0.0, 0, variant))
    loaded = call(mu, f("fx_engine_load"), effect, variant, CTL) & 0xFF
    call(mu, f("fx_engine_set_controls"), CTL)
    for _ in range(WARM_BLOCKS):
        mu.mem_write(RX, noise.block())
        call(mu, f("fx_engine_process"), RX, TX, BLOCK)
    rec["on"] = True
    sum2 = 0.0
    for _ in range(MEASURE_BLOCKS):
        mu.mem_write(RX, noise.block())
        call(mu, f("fx_engine_process"), RX, TX, BLOCK)
        rec["seq"].append(None)
        for t in struct.unpack(f"<{BLOCK}I", mu.mem_read(TX, 4 * BLOCK)):
            left = (t >> 16) - 65536 if (t >> 16) & 0x8000 else (t >> 16)
            sum2 += (left / 32768.0) ** 2
    rec["on"] = False
    counts, taken, prev = {}, {}, None
    for item in rec["seq"]:
        if item is None:
            prev = None
            continue
        a, s = item
        x = a
        while x < a + s:
            counts[x] = counts.get(x, 0) + 1
            if x not in next_addr:
                break
            x = next_addr[x]
        if prev is not None:
            pa, ps = prev
            last = max((y for y in range(pa, pa + ps) if y in dis), default=None)
            if last is not None and a != pa + ps:
                taken[last] = taken.get(last, 0) + 1
        prev = item
    rms = math.sqrt(sum2 / (MEASURE_BLOCKS * BLOCK))
    return loaded, counts, taken, (20 * math.log10(rms) if rms else -200.0)


COND = ("eq", "ne", "cs", "hs", "cc", "lo", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le", "al")


def nregs(ops):
    m = re.search(r"\{([^}]*)\}", ops)
    if not m:
        return 1
    n = 0
    for part in (p.strip() for p in m.group(1).split(",")):
        if "-" in part:
            a, b = part.split("-")
            n += int(re.sub(r"\D", "", b)) - int(re.sub(r"\D", "", a)) + 1
        elif part:
            n += 1
    return n


def cycles(mnemonic, ops, n, n_taken):
    """(low, high) cycles for n executions, Cortex-M33 timings."""
    m = mnemonic.lower().split(".")[0]
    nt = n - n_taken
    if m in ("bl", "blx", "bx"):
        return 2 * n, 4 * n
    if m == "b":
        return 2 * n, 3 * n
    if (m.startswith("b") and m[1:] in COND) or m in ("cbz", "cbnz"):
        return 2 * n_taken + nt, 3 * n_taken + nt
    if m.startswith("it") and set(m[2:]) <= set("te"):
        return 0, n
    if m in ("pop", "ldm", "ldmia", "ldmfd", "ldmdb"):
        k = nregs(ops)
        return (2 + k) * n if "pc" in ops else (1 + k) * n, (4 + k) * n if "pc" in ops else (1 + k) * n
    if m in ("push", "stm", "stmia", "stmdb", "stmfd", "vpush", "vpop", "vldm", "vstm", "vldmia", "vstmia", "vldmdb", "vstmdb"):
        k = nregs(ops)
        return (1 + k) * n, (1 + k) * n
    if m.startswith(("vldr", "vstr")):
        return 2 * n, 2 * n
    if m.startswith(("vdiv", "vsqrt")):
        return 14 * n, 14 * n
    if m.startswith(("vmla", "vmls", "vfma", "vfms", "vnmla", "vnmls")):
        return 3 * n, 3 * n
    if m.startswith("v"):
        return n, n
    if m.startswith(("ldrd", "strd")):
        return 2 * n, 3 * n
    if m.startswith("ldr"):
        return n, 2 * n
    if m.startswith("str"):
        return n, n
    if m in ("sdiv", "udiv"):
        return 2 * n, 12 * n
    if m.startswith(("smull", "umull", "smlal", "umlal")):
        return n, 2 * n
    if m in ("dmb", "dsb", "isb"):
        return n, 4 * n
    return n, n


def main():
    elf = ELF.read_bytes()
    syms = load_symbols()
    dis, func_of = load_disassembly()
    addrs = sorted(dis)
    next_addr = dict(zip(addrs, addrs[1:]))
    budget = CLOCK / RATE
    print(f"Emulated (Unicorn, Cortex-M33): {ELF.relative_to(ROOT)}; budget {budget:.0f} cycles per frame at 150 MHz")
    print(f"{'effect':<16} {'instr':>6} {'cyc low':>8} {'cyc high':>8} {'% low':>6} {'% high':>6} {'from RAM':>8} {'wet dBFS':>8}")
    for name, effect, variant in CASES:
        loaded, counts, taken, wet = measure(elf, syms, dis, next_addr, effect, variant)
        if not loaded:
            print(f"{name:<16} did not load")
            continue
        frames = MEASURE_BLOCKS * BLOCK
        lo = hi = 0
        for a, n in counts.items():
            c = cycles(*dis[a], n, taken.get(a, 0))
            lo += c[0]
            hi += c[1]
        total = sum(counts.values())
        ram = sum(n for a, n in counts.items() if a >= RAM)
        print(f"{name:<16} {total / frames:6.0f} {lo / frames:8.0f} {hi / frames:8.0f} {100 * lo / frames / budget:5.1f}% "
              f"{100 * hi / frames / budget:5.1f}% {100 * ram / total:7.0f}% {wet:8.1f}")


if __name__ == "__main__":
    main()
