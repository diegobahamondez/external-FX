// Host stand-in for hardware/sync.h (test/settings_test.c)
#ifndef HOST_SYNC_H
#define HOST_SYNC_H

#include <stdint.h>

static inline uint32_t save_and_disable_interrupts(void) {
    return 0;
}

static inline void restore_interrupts(uint32_t s) {
    (void)s;
}

#endif
