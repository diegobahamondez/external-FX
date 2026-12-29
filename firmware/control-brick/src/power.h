// Control brick: bypass relay K1, power fail and the watchdog (schematic rev 0.8, ADR-017, design 6a).
//
//   RELAY_EN  GPIO23 -> R83 4.7 k -> Q1 gate (R84 100 k to GND): high = K1 on = the stack in the path. U10A pulls
//             the gate low below about 10.0 V whatever the firmware does; a reset floats GPIO23 and R84 releases K1.
//   PWR_OK    GPIO47 from U10B (R90 10 k to +3V3): low = the 12 V is below about 10.0 V. Its falling edge
//             interrupt releases K1 and writes pending settings into the erased page kept ready (one page
//             program); no other flash write starts until it has been high again for a second.
//   Watchdog  2 s, fed by the main loop and the long bus scans. A hang releases K1 through the reset. Three
//             watchdog resets in a row (counted in a watchdog scratch register, kept through the reset) keep K1
//             released ("FAULT") until power is cycled; 60 s of normal running clear the count.
//
// The decision when K1 may close is logic/bypass.c.

#ifndef POWER_H
#define POWER_H

#include <stdbool.h>
#include <stdint.h>

#include "bypass.h"

#define POWER_WATCHDOG_MS 2000u
#define POWER_FAULT_RESETS 3u

// first thing in main: K1 off, PWR_OK input and interrupt, the crash count from before the reset
void power_init(void);

// main loop, every pass: feeds the watchdog, applies the bypass decision to RELAY_EN
void power_poll(uint32_t now_ms, bool ready, bool end_cap);

// starts the watchdog (after the start-up scan)
void power_watchdog_start(void);
void power_watchdog_kick(void);

bool power_ok(void);              // PWR_OK high now
bool power_failing(void);         // fell, and not yet high again for a second: no flash writes
uint32_t power_fail_count(void);  // PWR_OK falling edges since reset
bool power_fail_saved(void);      // the last power-fail save wrote its record (or nothing was pending)
uint32_t power_watchdog_resets(void);  // watchdog resets in a row before this start
const bypass_t *power_bypass(void);

// a reset the firmware starts: K1 off, pending settings saved, then BOOTSEL (USB drive / picotool) or a reboot
void power_reboot_to_bootsel(void);
void power_reboot(void);

#endif
