"""ELF -> UF2 for the RP2350 (Arm secure), so the benchmark builds without picotool.

Usage: python elf2uf2.py input.elf output.uf2

Takes every PT_LOAD segment by its load (physical) address, keeps the ones in flash (0x10000000-0x11000000) and
writes 256-byte UF2 blocks with the RP2350-ARM-S family ID. The SDK's crt0 already embeds the IMAGE_DEF block the
RP2350 boot ROM looks for; picotool would only add hashing / signing, which an unsigned Pico 2 does not need.
"""

import struct
import sys

UF2_MAGIC_START0 = 0x0A324655
UF2_MAGIC_START1 = 0x9E5D5157
UF2_MAGIC_END = 0x0AB16F30
UF2_FLAG_FAMILY_ID = 0x00002000
FAMILY_RP2350_ARM_S = 0xE48BFF59
FLASH_START = 0x10000000
FLASH_END = 0x11000000
PAGE = 256


def flash_image(elf: bytes) -> dict[int, bytearray]:
    if elf[:4] != b"\x7fELF" or elf[4] != 1:
        raise ValueError("not a 32-bit ELF file")
    phoff, = struct.unpack_from("<I", elf, 0x1C)
    phentsize, phnum = struct.unpack_from("<HH", elf, 0x2A)
    pages: dict[int, bytearray] = {}
    for i in range(phnum):
        p_type, p_offset, _vaddr, p_paddr, p_filesz, _memsz, _flags, _align = struct.unpack_from(
            "<8I", elf, phoff + i * phentsize)
        if p_type != 1 or p_filesz == 0:
            continue
        if not (FLASH_START <= p_paddr < FLASH_END):
            continue
        data = elf[p_offset:p_offset + p_filesz]
        for k, byte in enumerate(data):
            address = p_paddr + k
            base = address & ~(PAGE - 1)
            page = pages.setdefault(base, bytearray(b"\x00" * PAGE))
            page[address - base] = byte
    if not pages:
        raise ValueError("no loadable segments in flash")
    return pages


def write_uf2(pages: dict[int, bytearray]) -> bytes:
    out = bytearray()
    addresses = sorted(pages)
    for index, address in enumerate(addresses):
        header = struct.pack("<8I", UF2_MAGIC_START0, UF2_MAGIC_START1, UF2_FLAG_FAMILY_ID, address, PAGE, index,
                             len(addresses), FAMILY_RP2350_ARM_S)
        payload = bytes(pages[address]) + b"\x00" * (476 - PAGE)
        out += header + payload + struct.pack("<I", UF2_MAGIC_END)
    return bytes(out)


def main() -> None:
    elf_path, uf2_path = sys.argv[1], sys.argv[2]
    with open(elf_path, "rb") as f:
        pages = flash_image(f.read())
    with open(uf2_path, "wb") as f:
        f.write(write_uf2(pages))
    lo, hi = min(pages), max(pages) + PAGE
    print(f"{uf2_path}: {len(pages)} blocks, 0x{lo:08X}-0x{hi:08X} ({(hi - lo) / 1024:.1f} kB)")


if __name__ == "__main__":
    main()
