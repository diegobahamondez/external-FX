// Control brick: bypass relay, power fail, watchdog. See power.h.

#include "power.h"

#include "board.h"
#include "hardware/gpio.h"
#include "hardware/structs/watchdog.h"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include "pico/time.h"
#include "settings.h"

#define CRASH_MAGIC 0xFA170000u
#define CRASH_MAGIC_MASK 0xFFFF0000u
#define CRASH_CLEAR_MS 60000u
#define POWER_REARM_MS 1000u
#define K1_RELEASE_MS 20u  // G6K: 3 ms max release; margin before a reset

static bypass_t bypass;
static volatile uint32_t fail_count;
static volatile bool fail_saved = true;
static volatile uint32_t last_fall_ms;
static uint32_t crash_resets;
static bool crash_cleared;
static bool watchdog_on;

static uint32_t ms_now(void) {
    return to_ms_since_boot(get_absolute_time());
}

static void relay(bool on) {
    gpio_put(PIN_RELAY_EN, on);
}

static void pwr_ok_irq(uint gpio, uint32_t events) {
    if (gpio != PIN_PWR_OK || !(events & GPIO_IRQ_EDGE_FALL)) {
        return;
    }
    relay(false);  // U10A already pulls the gate low; this keeps RELAY_EN from fighting it
    fail_count++;
    last_fall_ms = ms_now();
    fail_saved = settings_power_fail_save();
}

void power_init(void) {
    gpio_init(PIN_RELAY_EN);
    gpio_put(PIN_RELAY_EN, 0);
    gpio_set_dir(PIN_RELAY_EN, GPIO_OUT);

#if BOARD_HAS_PWR_OK
    gpio_init(PIN_PWR_OK);
    gpio_set_dir(PIN_PWR_OK, GPIO_IN);
    gpio_disable_pulls(PIN_PWR_OK);  // R90 10 k to +3V3
    gpio_set_irq_enabled_with_callback(PIN_PWR_OK, GPIO_IRQ_EDGE_FALL, true, pwr_ok_irq);
    if (!gpio_get(PIN_PWR_OK)) {
        last_fall_ms = ms_now();
    }
#else
    (void)pwr_ok_irq;
#endif

    // watchdog resets in a row: scratch 0 survives a watchdog reset (the SDK uses 4-7), power-on clears it
    uint32_t s = watchdog_hw->scratch[0];
    uint32_t n = (s & CRASH_MAGIC_MASK) == CRASH_MAGIC ? (s & 0xFFFFu) : 0u;
    n = watchdog_enable_caused_reboot() ? n + 1u : 0u;
    watchdog_hw->scratch[0] = CRASH_MAGIC | n;
    crash_resets = n;
    bypass_init(&bypass, n >= POWER_FAULT_RESETS);
}

bool power_ok(void) {
#if BOARD_HAS_PWR_OK
    return gpio_get(PIN_PWR_OK);
#else
    return true;
#endif
}

bool power_failing(void) {
    if (!power_ok()) {
        return true;
    }
    return fail_count > 0 && ms_now() - last_fall_ms < POWER_REARM_MS;
}

void power_poll(uint32_t now_ms, bool ready, bool end_cap) {
    if (watchdog_on) {
        watchdog_update();
    }
    if (!crash_cleared && now_ms >= CRASH_CLEAR_MS) {
        crash_cleared = true;
        watchdog_hw->scratch[0] = CRASH_MAGIC;  // ran normally for a minute: the next crash counts from 1
    }
    bool on = bypass_update(&bypass, now_ms, ready, end_cap, !power_failing());
    relay(on);
}

void power_watchdog_start(void) {
    watchdog_enable(POWER_WATCHDOG_MS, true);  // paused while a debugger halts the cores
    watchdog_on = true;
}

void power_watchdog_kick(void) {
    if (watchdog_on) {
        watchdog_update();
    }
}

uint32_t power_fail_count(void) {
    return fail_count;
}

bool power_fail_saved(void) {
    return fail_saved;
}

uint32_t power_watchdog_resets(void) {
    return crash_resets;
}

const bypass_t *power_bypass(void) {
    return &bypass;
}

static void prepare_reset(void) {
    bypass_force_off(&bypass);
    relay(false);
    if (!power_failing()) {
        settings_save_now();
    }
    watchdog_hw->scratch[0] = CRASH_MAGIC;  // a requested reset is not a crash
    sleep_ms(K1_RELEASE_MS);
}

void power_reboot_to_bootsel(void) {
    prepare_reset();
    reset_usb_boot(0, 0);
}

void power_reboot(void) {
    prepare_reset();
    watchdog_reboot(0, 0, 1);
    while (true) {
        tight_loop_contents();
    }
}
