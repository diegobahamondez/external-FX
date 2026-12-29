// Control brick: bypass relay decision. See bypass.h.

#include "bypass.h"

void bypass_init(bypass_t *b, bool fault_lockout) {
    b->state = fault_lockout ? BYPASS_FAULT : BYPASS_STARTING;
    b->fault = fault_lockout;
    b->forced = false;
    b->good_last = false;
    b->power_last = false;
    b->good_since_ms = 0;
    b->power_since_ms = 0;
    b->switches = 0;
}

bool bypass_relay(const bypass_t *b) {
    return b->state == BYPASS_STACK;
}

bool bypass_update(bypass_t *b, uint32_t now_ms, bool ready, bool end_cap, bool power_ok) {
    bool was_on = bypass_relay(b);
    if (power_ok && !b->power_last) {
        b->power_since_ms = now_ms;  // 12 V up (or back): VBIAS and C40 / C42 start settling from here
    }
    b->power_last = power_ok;
    bypass_state_t s;
    bool good = false;
    if (b->forced) {
        s = BYPASS_RESET;
    } else if (b->fault) {
        s = BYPASS_FAULT;
    } else if (!power_ok) {
        s = BYPASS_POWER_LOW;
    } else if (!end_cap) {
        s = BYPASS_NO_END_CAP;
    } else {
        good = ready;  // the 1 s counts from here; the 4 s since PWR_OK went high runs alongside
        s = BYPASS_STARTING;
    }
    if (good) {
        if (!b->good_last) {
            b->good_since_ms = now_ms;
        }
        bool held = now_ms - b->good_since_ms >= BYPASS_REARM_MS;
        bool settled = now_ms - b->power_since_ms >= BYPASS_SETTLE_MS;
        if (was_on || (held && settled)) {
            s = BYPASS_STACK;
        }
    }
    b->good_last = good;
    b->state = s;
    if (bypass_relay(b) != was_on) {
        b->switches++;
    }
    return bypass_relay(b);
}

void bypass_force_off(bypass_t *b) {
    b->forced = true;
    if (b->state == BYPASS_STACK) {
        b->switches++;
    }
    b->state = BYPASS_RESET;
}

const char *bypass_state_name(bypass_state_t s) {
    switch (s) {
        case BYPASS_STACK:
            return "STACK";
        case BYPASS_NO_END_CAP:
            return "NO END CAP";
        case BYPASS_POWER_LOW:
            return "POWER LOW";
        case BYPASS_FAULT:
            return "FAULT";
        case BYPASS_RESET:
            return "RESET";
        case BYPASS_STARTING:
        default:
            return "BYPASS";
    }
}
