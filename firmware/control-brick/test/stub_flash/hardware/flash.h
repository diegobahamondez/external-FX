// Host stand-in for the Pico SDK's hardware/flash.h (test/settings_test.c): a small NOR flash in RAM. Erase sets
// bytes to 0xFF, program ANDs (as NOR does), and a program can be cut short to simulate a power loss.
#ifndef HOST_FLASH_H
#define HOST_FLASH_H

#include <stddef.h>
#include <stdint.h>

#define FLASH_PAGE_SIZE 256u
#define FLASH_SECTOR_SIZE 4096u

extern uint8_t host_flash[];
#define XIP_BASE ((uintptr_t)host_flash)

void flash_range_erase(uint32_t offs, size_t count);
void flash_range_program(uint32_t offs, const uint8_t *data, size_t count);

#endif
