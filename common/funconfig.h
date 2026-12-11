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
    // FS uses the validated 20 MHz flash operating point. CH585 HS runs at
    // 78 MHz and lowers the clock for RAM-only flash command transactions.

    #define FUNCONF_USE_HSI 0
    #define FUNCONF_USE_HSE 1
    #define HSE_VALUE 32000000UL
    #if defined(CH585) && CH32UF2_USB_HS
        #define CLK_SOURCE_CH5XX CLK_SOURCE_HSE_PLL_78MHz
        #define FUNCONF_SYSTEM_CORE_CLOCK 78000000
    #elif defined(CH584) || defined(CH585)
        #define CLK_SOURCE_CH5XX CLK_SOURCE_HSE_PLL_19_5MHz
        #define FUNCONF_SYSTEM_CORE_CLOCK 19500000
    #else
        #define CLK_SOURCE_CH5XX CLK_SOURCE_PLL_20MHz
        #define FUNCONF_SYSTEM_CORE_CLOCK 20000000
    #endif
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
