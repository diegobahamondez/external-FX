// Control brick: USB-C J9 as a device (schematic rev 0.8, design 2a, CTL-012).
//
// The Pico SDK's USB stdio (TinyUSB, core 0 interrupts): a CDC serial console that mirrors the UART log, and the
// SDK's reset interface, so `picotool reboot -u` / `picotool load -x` or opening the port at 1200 baud restarts
// into BOOTSEL for a firmware update. Any reset floats RELAY_EN and K1 drops back to bypass (R84).
//
// VBUS powers nothing (the board runs from 12 V). VBUS_DET (GPIO39, VBUS / 2 through R95 / R96) gates the D+
// pull-up: the device appears only while a host supplies VBUS, and never back-drives an unpowered host.
//
// Console commands (one per line): help, status, save, reboot, bootsel.

#ifndef USB_H
#define USB_H

#include <stdbool.h>
#include <stdint.h>

void usb_init(void);

// main loop: VBUS_DET -> D+ pull-up (debounced 20 ms), console input
void usb_poll(uint32_t now_ms);

bool usb_vbus(void);       // a host supplies VBUS
bool usb_console(void);    // a terminal has the CDC port open

#endif
