// Control brick: USB device and console. See usb.h.

#include "usb.h"

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "hardware/gpio.h"
#include "pico/stdio.h"
#include "pico/stdio_usb.h"
#include "power.h"
#include "settings.h"
#include "tusb.h"

#define VBUS_DEBOUNCE_MS 20u
#define LINE_MAX 32

static bool vbus_state;
static bool vbus_raw_last;
static uint32_t vbus_change_ms;
static char line[LINE_MAX];
static unsigned line_len;

static void set_pullup(bool on) {
    if (on) {
        tud_connect();
    } else {
        tud_disconnect();
    }
}

void usb_init(void) {
    gpio_init(PIN_VBUS_DET);
    gpio_set_dir(PIN_VBUS_DET, GPIO_IN);
    // VBUS / 2 = 2.5 V through 50 k: the default pull-down (about 50 k) would pull it below VIH
    gpio_disable_pulls(PIN_VBUS_DET);
    stdio_usb_init();  // TinyUSB turns the D+ pull-up on in its init; switched off at once without a host
    vbus_state = gpio_get(PIN_VBUS_DET);
    vbus_raw_last = vbus_state;
    set_pullup(vbus_state);
}

bool usb_vbus(void) {
    return vbus_state;
}

bool usb_console(void) {
    return stdio_usb_connected();
}

static void command(const char *cmd) {
    if (strcmp(cmd, "status") == 0) {
        app_print_status();
    } else if (strcmp(cmd, "save") == 0) {
        settings_save_now();
        printf("settings saved (%lu records since power-up)\n", (unsigned long)settings_save_count());
    } else if (strcmp(cmd, "reboot") == 0) {
        printf("rebooting: relay off\n");
        power_reboot();
    } else if (strcmp(cmd, "bootsel") == 0) {
        printf("BOOTSEL: relay off, then the RP2350 USB drive / picotool\n");
        power_reboot_to_bootsel();
    } else if (cmd[0] != '\0') {
        printf("commands: status, save, reboot, bootsel\n");
    }
}

static void console_poll(void) {
    for (int n = 0; n < 16; n++) {
        int c = getchar_timeout_us(0);
        if (c < 0) {
            return;
        }
        if (c == '\r' || c == '\n') {
            line[line_len] = '\0';
            line_len = 0;
            command(line);
        } else if (line_len < LINE_MAX - 1u) {
            line[line_len++] = (char)c;
        }
    }
}

void usb_poll(uint32_t now_ms) {
    bool raw = gpio_get(PIN_VBUS_DET);
    if (raw != vbus_raw_last) {
        vbus_raw_last = raw;
        vbus_change_ms = now_ms;
    } else if (raw != vbus_state && now_ms - vbus_change_ms >= VBUS_DEBOUNCE_MS) {
        vbus_state = raw;
        set_pullup(raw);
    }
    console_poll();
}
