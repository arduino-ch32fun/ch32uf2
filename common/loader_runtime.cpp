#include "common.h"

#if defined(CH32H417) || defined(CH32V467) || defined(CH32X315)

#include "loader_runtime.h"

#if defined(CH32V467)
    #include "../CH32V467/clock.h"
#endif

uint32_t loaderMillis() {

    constexpr uint32_t ticksPerMillisecond = FUNCONF_SYSTEM_CORE_CLOCK / 1000;
    static uint32_t previous;
    static uint32_t elapsed;
    const uint32_t now = *reinterpret_cast<volatile uint32_t *>(0xe000f008);
    const uint32_t milliseconds = (now - previous) / ticksPerMillisecond;

    previous += milliseconds * ticksPerMillisecond;
    elapsed += milliseconds;

    return elapsed;

}

extern "C" void loader_main() {

    #if defined(CH32X315)
        // Entry into UF2 closes the application double-tap window.
        RCC->RSTSCKR |= RCC_RMVF;
    #endif

    #if defined(CH32V467)
        ch32v4x7_clock_init();
    #elif !defined(CH32X315)
        FLASH->ACTLR = (FLASH->ACTLR & ~3UL) | FLASH_ACTLR_EHMOD;
    #endif

    SysTick->CTLR = 0;
    *reinterpret_cast<volatile uint32_t *>(0xe000f008) = 0;
    *reinterpret_cast<volatile uint32_t *>(0xe000f00c) = 0;
    SysTick->CTLR = 5;

    loaderSetup();

    __enable_irq();

    for (;;) {
        loaderPoll();
    }
    
}

#endif
