#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "ch32fun.h"
#include "ch32uf2_timing.h"
#include "ch32uf2_marker.h"

#ifndef CH32V10x
    #error ch32uf2_v103.h requires a CH32V103 ch32fun target
#endif

typedef struct {
    uint32_t magic;
    uint32_t inverse;
} CH32UF2V103TapState;

static inline uint32_t ch32uf2_read_marker(void) {

    #if (defined(MCU_PACKAGE) && MCU_PACKAGE == 2) || (defined(CH32UF2_RAM_SIZE) && CH32UF2_RAM_SIZE < 20480)
        return 0;
    #else
        return *(const volatile uint32_t *)0x1ffff7fcUL;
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

    volatile uint8_t *usb = (volatile uint8_t *)0x40023400UL;
    usb[0] = RB_UC_RESET_SIE | RB_UC_CLR_ALL;
    usb[1] = 0;

    Delay_Ms(3);

    RCC->CTLR |= RCC_HSION;
    while ( !(RCC->CTLR & RCC_HSIRDY) ) {}

    RCC->CFGR0 &= ~RCC_SW;
    while ( RCC->CFGR0 & RCC_SWS ) {}

    RCC->CTLR &= ~RCC_PLLON;
    while ( RCC->CTLR & RCC_PLLRDY ) {}

    // With BOOT0 low, system flash can be read but not executed. Once the copy
    // starts it can overwrite application RAM, so use registers until entry.
    // Write the request after the last C call. It can overlap the old stack.
    __asm__ volatile(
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

static inline void ch32uf2_v103_disarm_double_tap(volatile CH32UF2V103TapState *state) {

    state->magic = 0;
    state->inverse = 0;

}

// The caller keeps state in SRAM that startup does not clear, such as .noinit.
// Returns true when the caller must clear the request after the tap window.
static inline bool ch32uf2_v103_arm_double_tap(volatile CH32UF2V103TapState *state) {

    const uint32_t magic = 0x44544632UL;
    const uint32_t flags = RCC->RSTSCKR;
    const bool reset_trigger = !(flags & RCC_PORRSTF) &&
                               (flags & (RCC_PINRSTF | RCC_SFTRSTF)) &&
                               ch32uf2_v103_installed();
    RCC->RSTSCKR |= RCC_RMVF;

    if ( reset_trigger && state->magic == magic && state->inverse == ~magic ) {
        
        if ( ch32uf2_v103_enter() ) {
            __builtin_unreachable();
        }
    }

    ch32uf2_v103_disarm_double_tap(state);

    if ( reset_trigger ) {

        state->magic = magic;
        state->inverse = ~magic;

    }

    return reset_trigger;

}

// Convenience entry for applications that don't maintain a millisecond tick.
static inline void ch32uf2_v103_double_tap(volatile CH32UF2V103TapState *state) {

    if ( ch32uf2_v103_arm_double_tap(state) ) {

        Delay_Ms(CH32UF2_DOUBLE_TAP_MS);

        ch32uf2_v103_disarm_double_tap(state);
        
    }

}
