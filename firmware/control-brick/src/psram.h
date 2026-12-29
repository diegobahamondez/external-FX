// Control brick: PSRAM U9 (APS6404L-3SQR-SN, 8 MB) on the QSPI bus beside the flash, chip select XIP_CS1n on
// GPIO0 with the 10 k pull-up R64 (schematic rev 0.8, ADR-017).
//
// psram_init() resets the chip, checks its ID (AP Memory, known-good die), puts it in QPI mode and maps it as
// QMI window 1: 0x11000000 cached, 0x15000000 uncached. A short test then writes and reads back every address
// line and a 4 kB-stride walk. Any failure leaves the PSRAM unused (the beat repeat falls back to 0.9 s of
// SRAM) and says so on the UART and in the Info menu.

#ifndef PSRAM_H
#define PSRAM_H

#include <stdbool.h>
#include <stdint.h>

// core 0, before core 1 starts: detect, map, test; attaches the memory to fx/bigmem. Returns its size in bytes,
// 0 when it is absent or failed.
uint32_t psram_init(void);

// after flash_range_erase / flash_range_program (interrupts still off): the boot ROM's flash routines rewrite
// QMI window 1; this puts the PSRAM configuration back. Does nothing without PSRAM.
void psram_restore(void);

// for the UART log and the Info menu: "8 MB", "none", "ID 0d/5d FAIL", "test FAIL"
const char *psram_status(void);

#endif
