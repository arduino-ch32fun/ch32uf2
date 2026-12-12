#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "ch32fun.h"
#include "ch32uf2_timing.h"
#include "ch32uf2_marker.h"
#include "ch32uf2_reset_tap.h"

#ifndef CH32V10x
    #error ch32uf2_v103.h requires a CH32V103 ch32fun target
#endif

static inline uint32_t ch32uf2_read_marker(void) {

    #if (defined(MCU_PACKAGE) && MCU_PACKAGE == 2) || (defined(CH32UF2_RAM_SIZE) && CH32UF2_RAM_SIZE < 20480)
        return 0;
    #else
        return *(const volatile uint32_t*)0x1ffff7fcUL;
    #endif

}

static inline bool ch32uf2_v103_installed(void) {

    return ch32uf2_marker_valid(ch32uf2_read_marker());

}

// Call from foreground code after SystemInit(). A successful handoff never returns.
static inline bool ch32uf2_v103_enter(void) {

    if ( !ch32uf2_v103_installed() ) {

        return false;

    }

    __disable_irq();
    ch32uf2_reset_tap_end();

    volatile uint8_t* usb = (volatile uint8_t*)0x40023400UL;
    usb[0] = RB_UC_RESET_SIE | RB_UC_CLR_ALL;
    usb[1] = 0;

    Delay_Ms(3);

    RCC->CTLR |= RCC_HSION;
    while ( !(RCC->CTLR & RCC_HSIRDY) ) { }

    RCC->CFGR0 &= ~RCC_SW;
    while ( RCC->CFGR0 & RCC_SWS ) { }

    RCC->CTLR &= ~RCC_PLLON;
    while ( RCC->CTLR & RCC_PLLRDY ) { }

    // With BOOT0 low, system flash can be read but not executed. Once the copy
    // starts it can overwrite application RAM, so use registers until entry.
    // Write the request after the last C call. It can overlap the old stack.
    __asm__ volatile (
        "li a0, 0x1ffff000\n"
        "li a1, 0x20001000\n"
        "mv t0, a1\n"
        "li a2, 512\n"
        "1: lw a3, 0(a0)\n"
        "sw a3, 0(a1)\n"
        "addi a0, a0, 4\n"
        "addi a1, a1, 4\n"
        "addi a2, a2, -1\n"
        "bnez a2, 1b\n"
        "li sp, 0x20005000\n"
        "li a0, 0x32465554\n"
        "sw a0, -8(sp)\n"
        "sw t0, -4(sp)\n"
        "fence.i\n"
        "jr t0\n"
        ::: "a0", "a1", "a2", "a3", "t0", "memory"
        );

    __builtin_unreachable();

}

static inline void ch32uf2_v103_disarm_double_tap(void) {
    ch32uf2_reset_tap_end();
}

// Returns true when the caller must close the window after 500 ms.
static inline bool ch32uf2_v103_arm_double_tap(void) {

    if ( !ch32uf2_v103_installed() ) {
        return false;
    }

    bool armed;
    if ( ch32uf2_reset_tap_begin(&armed) ) {
        ch32uf2_v103_enter();
    }
    return armed;
}

static inline void ch32uf2_v103_double_tap(void) {

    if ( ch32uf2_v103_arm_double_tap() ) {
        Delay_Ms(CH32UF2_DOUBLE_TAP_MS);
        ch32uf2_v103_disarm_double_tap();
    }
}
