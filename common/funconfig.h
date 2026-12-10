#pragma once

// CH32UF2 has its own hidden-region entry point and vector table.

#if defined(CH32H417) || defined(CH32V467)

    #define FUNCONF_OVERRIDE_STARTUP 1
    #define FUNCONF_USE_HSI 1
    #define FUNCONF_USE_HSE 0
    #define FUNCONF_SYSTEM_CORE_CLOCK CH32UF2_CPU_HZ

#elif defined(CH57x) || defined(CH58x)

    #define FUNCONF_OVERRIDE_STARTUP 1

    // CH57x and CH58x use a 32 MHz crystal to feed the fixed PLL and USB clock.
    // Use the already validated 20 MHz flash operating point for programming.

    #define FUNCONF_USE_HSI 0
    #define FUNCONF_USE_HSE 1
    #define HSE_VALUE 32000000UL
    #define CLK_SOURCE_CH5XX CLK_SOURCE_PLL_20MHz
    #define FUNCONF_SYSTEM_CORE_CLOCK 20000000
    #define FUNCONF_USE_CLK_SEC 0

#else

    #define FUNCONF_OVERRIDE_STARTUP 1

    // Reset entry always starts on HSI. An explicitly configured external clock
    // may then feed the system PLL; this is useful when USB clock tolerance cannot
    // be met by a particular chip's untrimmed HSI. Generic builds remain HSI-only
    // and never assume that a crystal is fitted.

    #ifdef CH32UF2_HSE_VALUE

        #define FUNCONF_USE_HSE 1
        #define FUNCONF_USE_HSI 0
        #define HSE_VALUE CH32UF2_HSE_VALUE

    #else

        #define FUNCONF_USE_HSE 0
        #define FUNCONF_USE_HSI 1

    #endif

    #define FUNCONF_USE_PLL 1
    #define FUNCONF_PLL_MULTIPLIER 12
    #define FUNCONF_SYSTEM_CORE_CLOCK 96000000
    
#endif

#define FUNCONF_USE_DEBUGPRINTF 0
#define FUNCONF_ENABLE_HPE 0
#define FUNCONF_SYSTICK_USE_HCLK 1
