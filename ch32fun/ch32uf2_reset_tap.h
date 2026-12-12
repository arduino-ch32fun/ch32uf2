#pragma once

#include <stdbool.h>
#include "ch32fun.h"

// Reset flags survive system reset and need no application RAM allocation.
// Returns true on a second external reset during the armed window.
static inline bool ch32uf2_reset_tap_begin(bool* armed) {

    const uint32_t flags = RCC->RSTSCKR;
    *armed = false;

    if ( flags & (RCC_PORRSTF | RCC_IWDGRSTF | RCC_WWDGRSTF) ) {
        RCC->RSTSCKR |= RCC_RMVF;
        return false;
    }

    if ( flags & RCC_SFTRSTF ) {
        if ( flags & RCC_PINRSTF ) {
            RCC->RSTSCKR |= RCC_RMVF;
            return true;
        }
        *armed = true;
        return false;
    }

    RCC->RSTSCKR |= RCC_RMVF;

    if ( flags & RCC_PINRSTF ) {
        // Set SFTRSTF with PINRSTF clear, then start the window on restart.
        __disable_irq();
        NVIC_SystemReset();
        for (;;) {}
    }

    return false;
}

static inline void ch32uf2_reset_tap_end(void) {
    RCC->RSTSCKR |= RCC_RMVF;
}
