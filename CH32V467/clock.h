#pragma once

#include "ch32fun.h"

// Clock sequence follows WCH EVT system_ch32v4x7.c (2025/12/01).
// HSI is 20 MHz. Keep SYSCLK and HCLK at the configured CPU frequency.
static inline void ch32v4x7_clock_init(void) {
    RCC->CTLR |= RCC_HSION;
    while (!(RCC->CTLR & RCC_HSIRDY)) {}
    RCC->CFGR0 &= 0x80ff0000U;
    while (RCC->CFGR0 & RCC_SWS) {}
    RCC->CTLR &= 0xfea6ffffU;
    RCC->CTLR &= 0xfffbffffU;
    RCC->CFGR0 &= 0xffc0ffffU;
    RCC->CFGR2 &= 0xffffefffU;
    RCC->CFGR2 &= 0x03f11800U;
    RCC->CFGR0 |= 0x20000000U;
    RCC->CFGR3 = 0;
    RCC->INTR = 0x008f0000U;
    FLASH->KEYR = 0x45670123U;
    FLASH->KEYR = 0xcdef89abU;
    FLASH->MODEKEYR = 0x45670123U;
    FLASH->MODEKEYR = 0xcdef89abU;
    FLASH->CTLR = (FLASH->CTLR & ~FLASH_CTLR_SCKMOD) |
        (CH32UF2_CPU_HZ > 60000000UL ? FLASH_CTLR_SCKMOD_Div2 : FLASH_CTLR_SCKMOD_Div1);
    FLASH->CTLR |= 0x8080U;
#if CH32UF2_CPU_HZ != 20000000UL
    // PSRAM takes SYSCLK before the HB prescaler. Divide at SYSPLL so PSRAM
    // does not see twice the configured CPU frequency.
    RCC->CFGR0 |= RCC_PPRE1_DIV4 | RCC_PPRE2_DIV4 |
        RCC_PLLSRC_HSI | (CH32UF2_CPU_HZ == 60000000UL ? RCC_PLLMULL12 :
                         CH32UF2_CPU_HZ == 120000000UL ? RCC_PLLMULL12 : RCC_PLLMULL20);
    RCC->CTLR |= RCC_PLLON;
    while (!(RCC->CTLR & RCC_PLLRDY)) {}
    RCC->CFGR2 |= RCC_SYSPLLSRC_PLL |
        (CH32UF2_CPU_HZ == 60000000UL ? RCC_SYSPLLDIV4 : RCC_SYSPLLDIV2);
    RCC->CFGR2 |= RCC_SYSPLL_GATE;
    RCC->CFGR0 = (RCC->CFGR0 & ~RCC_SW) | RCC_SW_PLL;
    while ((RCC->CFGR0 & RCC_SWS) != 8U) {}
#endif
}
