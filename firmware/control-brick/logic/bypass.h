// Control brick: when the bypass relay K1 may put the stack in the signal path (AUD-008, schematic rev 0.8).
//
// K1 released (RELAY_EN low): the mixer's send goes straight back to its return, unity. K1 energised: FX IN ->
// the brick chain -> the end cap -> the control brick -> FX OUT. The firmware energises it only when all of these
// have held for BYPASS_REARM_MS, and PWR_OK has held for BYPASS_SETTLE_MS:
//
//   - start-up done (codec configured, audio core running, stack scanned)
//   - an end cap: the ladder reads 0-5 bricks (or too many), not floating and not yet unknown
//   - PWR_OK high (12 V above about 10.3 V; U10A also drops K1 in hardware below 10.0 V)
//   - no crash lockout (3 watchdog resets in a row) and no reset about to happen
//
// Any of them failing releases K1 at once. Portable C, host-tested.
//
// Why BYPASS_SETTLE_MS counts from PWR_OK going high and not from reset: VBIAS (12VA / 2, filtered 5 k / 17 uF)
// moves with the 12 V, and while K1 is released the output capacitors C40 / C42 can only bleed through R50 / R60.
// Closing K1 before they have settled steps their charge into the mixer's return (a thump). That happens at
// power-up, and also when the 12 V comes back after a sag that tripped PWR_OK without resetting the MCU.
// 4 s is about 7 x R50 x C40, worst case (R50 / R60 22 k, C40 / C42 up to 22 uF + 10 %, no DC-bias loss):
// 5.8 V decays below 5 mV. Re-check it whenever R50 / R60 or C40 / C42 change (control-rev08-remaining-work 1.1).

#ifndef BYPASS_H
#define BYPASS_H

#include <stdbool.h>
#include <stdint.h>

#define BYPASS_SETTLE_MS 4000u  // PWR_OK high this long before K1 may close: VBIAS and C40 / C42 settled
#define BYPASS_REARM_MS 1000u   // all conditions held this long (end cap back, start-up done)

typedef enum {
    BYPASS_STARTING = 0,  // relay off: power-up, waiting for the conditions to hold
    BYPASS_STACK,         // relay on: the stack is in the path
    BYPASS_NO_END_CAP,
    BYPASS_POWER_LOW,
    BYPASS_FAULT,         // crash lockout: stays bypassed until power is cycled
    BYPASS_RESET,         // a reset (BOOTSEL, reboot) is about to happen: off for good
} bypass_state_t;

typedef struct {
    bypass_state_t state;
    bool fault;
    bool forced;
    bool good_last;       // all conditions held on the previous update
    bool power_last;      // power_ok on the previous update
    uint32_t good_since_ms;
    uint32_t power_since_ms;  // power_ok continuously since then (BYPASS_SETTLE_MS counts from here)
    uint32_t switches;    // relay transitions, for the Info menu
} bypass_t;

void bypass_init(bypass_t *b, bool fault_lockout);

// every main-loop pass. now_ms: time since reset; power_ok: PWR_OK high and not failing. Returns true = relay on.
bool bypass_update(bypass_t *b, uint32_t now_ms, bool ready, bool end_cap, bool power_ok);

// before a reset the firmware starts itself: relay off from now on
void bypass_force_off(bypass_t *b);

bool bypass_relay(const bypass_t *b);
const char *bypass_state_name(bypass_state_t s);  // "STACK", "BYPASS", "NO END CAP", ...

#endif
