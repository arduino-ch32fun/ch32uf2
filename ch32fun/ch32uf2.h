#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "ch32fun.h"
#include "ch32uf2_timing.h"
#include "ch32uf2_marker.h"

#if defined(CH32X315)
    #include "ch32uf2_reset_tap.h"
#endif

#if defined(CH32H41x) || defined(CH32V20x) || defined(CH32V30x) || defined(CH32V467) || defined(CH32X03x) || defined(CH32X315)

    static inline uint32_t ch32uf2_read_marker(void) {

        #if defined(CH32H41x)
            const uintptr_t marker = 0x1fffdffcUL;
        #elif defined(CH32X03x)
            const uintptr_t marker = 0x1fff0cfcUL;
        #else
            const uintptr_t marker = 0x1fffeffcUL;
        #endif

        return *(const volatile uint32_t*)marker;

    }

    static inline bool ch32uf2_installed(void) {

        return ch32uf2_marker_valid(ch32uf2_read_marker());

    }

    #if defined(CH32V20x) || defined(CH32V30x)

        static inline void ch32uf2_enable_backup(void) {

            RCC->APB1PCENR |= RCC_APB1Periph_PWR | RCC_APB1Periph_BKP;
            PWR->CTLR |= PWR_CTLR_DBP;

        }
    #endif

    // Call from foreground code. Returns false if the loader is missing.
    static inline bool ch32uf2_enter(void) {

        if ( !ch32uf2_installed() ) {

            return false;

        }

        __disable_irq();

        #if defined(CH32V20x) || defined(CH32V30x)

            ch32uf2_enable_backup();
            BKP->DATAR10 = 0xf016;

        #elif defined(CH32X315)

            FLASH->BOOT_MODEKEYR = FLASH_KEY1;
            FLASH->BOOT_MODEKEYR = FLASH_KEY2;
            FLASH->STATR = FLASH_STATR_BOOT_MODE;

            // Write the transient request only after the last C operation.
            // Reset without touching the application's stack again.
            __asm__ volatile (
                "li t0, 0x2000fff8\n"
                "li t1, 0x32465554\n"
                "sw t1, 0(t0)\n"
                "not t1, t1\n"
                "sw t1, 4(t0)\n"
                "fence iorw, iorw\n"
                "li t0, 0xe000e048\n"
                "li t1, 0xbeef0080\n"
                "sw t1, 0(t0)\n"
                "1: j 1b"
                ::: "t0", "t1", "memory"
            );
            __builtin_unreachable();

        #else

            #if defined(CH32H41x)
                const uintptr_t request_address = 0x2017fff8UL;
            #elif defined(CH32X03x)
                const uintptr_t request_address = 0x20004ff8UL;
            #else
                const uintptr_t request_address = (FLASH->OBR & CH32UF2_V467_SMALL_RAM_OPTION) ? CH32UF2_V467_SMALL_RAM_REQUEST_ADDRESS : CH32UF2_V467_REQUEST_ADDRESS;
            #endif

            volatile uint32_t* request = (volatile uint32_t*)request_address;
            request[0] = 0x32465554UL;
            request[1] = ~0x32465554UL;
        #endif

        #if defined(CH32H41x)

            FLASH->KEYR = FLASH_KEY1;
            FLASH->KEYR = FLASH_KEY2;
            FLASH->BOOT_MODEKEYR = FLASH_KEY1;
            FLASH->BOOT_MODEKEYR = FLASH_KEY2;
            FLASH->STATR = (FLASH->STATR & ~0x30UL) | FLASH_STATR_BOOT_MODE;
        #elif defined(CH32X03x)

            FLASH->BOOT_MODEKEYR = FLASH_KEY1;
            FLASH->BOOT_MODEKEYR = FLASH_KEY2;
            FLASH->STATR = FLASH_STATR_BOOT_MODE;
            RCC->RSTSCKR |= 0x01000000UL;
        #endif

        __asm__ volatile ("fence iorw, iorw" ::: "memory");

        #ifdef CH32X03x

            PFIC->CFGR = 0xbeef0080;

            for (;;) {
            }
        #else

            NVIC_SystemReset();

            return true;
        #endif

    }

// Call on every startup. V467 must call before SystemInit; X315 calls after it.
    static inline void ch32uf2_init(void) {

        if ( !ch32uf2_installed() ) {

            return;

        }

        #if defined(CH32V20x) || defined(CH32V30x)

            ch32uf2_enable_backup();

            const uint16_t request = BKP->DATAR10;
            const uint32_t flags = RCC->RSTSCKR;
            const bool warm_reset = !(flags & RCC_PORRSTF) && (flags & (RCC_PINRSTF | RCC_SFTRSTF));
            RCC->RSTSCKR |= RCC_RMVF;
            BKP->DATAR10 = 0;

            if ( request == 0xf016 || (request == 0xf017 && warm_reset) ) {

                __disable_irq();

                SysTick->CTLR = 0;
                __asm__ volatile ("li t0, 0x1fff8000\njr t0" ::: "t0", "memory");

                __builtin_unreachable();

            }

            BKP->DATAR10 = 0xf017;

            Delay_Ms(CH32UF2_DOUBLE_TAP_MS);

            BKP->DATAR10 = 0;
        #elif defined(CH32V467)

            uintptr_t pc;
            __asm__ volatile ("auipc %0, 0" : "=r" (pc));
            // The loader returns via physical CodeFlash. Dispatch only from its
            // reset alias so returning to the application cannot re-enter UF2.

            if ( pc < 0x08000000UL ) {

                __disable_irq();
                __asm__ volatile ("li t0, 0x1fff8000\njr t0" ::: "t0", "memory");

                __builtin_unreachable();

            }
        #elif defined(CH32X315)

            bool armed;

            if ( ch32uf2_reset_tap_begin(&armed) ) {
                ch32uf2_enter();
            }

            if ( armed ) {
                Delay_Ms(CH32UF2_DOUBLE_TAP_MS);
                ch32uf2_reset_tap_end();
            }
        #else

            static volatile uint32_t tap[2] __attribute__((section(".noinit")));
            const uint32_t magic = 0x44544632UL;
            const uint32_t flags = RCC->RSTSCKR;
            const bool warm_reset = !(flags & RCC_PORRSTF) && (flags & (RCC_PINRSTF | RCC_SFTRSTF));
            RCC->RSTSCKR |= RCC_RMVF;

            if ( warm_reset && tap[0] == magic && tap[1] == ~magic ) {

                tap[0] = tap[1] = 0;

                if ( ch32uf2_enter() ) {

                    __builtin_unreachable();

                }

            }

            tap[0] = tap[1] = 0;

            if ( warm_reset ) {

                tap[0] = magic;
                tap[1] = ~magic;

                Delay_Ms(CH32UF2_DOUBLE_TAP_MS);

                tap[0] = tap[1] = 0;

            }
        #endif

    }
#elif defined(CH32V10x)

    #include "ch32uf2_v103.h"

    static inline bool ch32uf2_installed(void) {

        return ch32uf2_v103_installed();

    }

    static inline bool ch32uf2_enter(void) {

        return ch32uf2_v103_enter();

    }

    static inline void ch32uf2_init(void) {

        static volatile CH32UF2V103TapState tap __attribute__((section(".noinit")));
        ch32uf2_v103_double_tap(&tap);

    }
#elif defined(CH570_CH572)

    // Boot/InfoFlash reads use the ROM command interface from SRAM, preserving
    // the flash configuration and caller interrupt state just like the UID reader.

    #define CH32UF2_RAM_CODE __attribute__((section(".highcode"), noinline))

    static CH32UF2_RAM_CODE bool ch32uf2_ch572_ready(void) {

        for (uint32_t remaining = 100000; remaining; --remaining) {

            if ( !(R8_FLASH_CTRL & 0x80)) {

                return true;

            }
        }

        return false;

    }

    static CH32UF2_RAM_CODE bool ch32uf2_ch572_out(uint8_t value) {

        if ( !ch32uf2_ch572_ready()) {

            return false;

        }

        R8_FLASH_DATA = value;

        return true;

    }

    static CH32UF2_RAM_CODE void ch32uf2_ch572_command(uint8_t command) {

        R8_FLASH_CTRL = 0;
        R8_FLASH_CTRL = 0x05;

        __asm__ volatile ("nop\nnop" ::: "memory");

        R8_FLASH_DATA = command;

    }

    static CH32UF2_RAM_CODE bool ch32uf2_ch572_read_rom(uint32_t* word) {

        uint32_t status;
        __asm__ volatile ("csrrc %0, mstatus, %1" : "=r" (status) : "r" (0x88) : "memory");
        uint8_t saved = R8_GLOB_ROM_CFG;

        // Do not disturb an erase/write operation initiated by another component.
        if ((saved & RB_ROM_CODE_WE) || (R8_FLASH_CTRL & 0x80)) {

            __asm__ volatile ("csrw mstatus, %0" : : "r" (status) : "memory");

            return false;

        }

        SYS_SAFE_ACCESS(R8_GLOB_ROM_CFG = RB_ROM_CTRL_EN; );

        R8_FLASH_CTRL = 0x04;

        ch32uf2_ch572_command(0xff);

        bool ok = ch32uf2_ch572_out(0xff) && ch32uf2_ch572_ready();

        R8_FLASH_CTRL = 0;

        if ( ok ) {

            ch32uf2_ch572_command(0x0b);
            uint32_t address = 0x3dffcUL;

            // Three address bytes followed by two zero/dummy bytes, as in upstream.
            for (unsigned index = 0; index < 5 && ok; ++index) {

                ok = ch32uf2_ch572_out((uint8_t)(address >> 16));
                address <<= 8;

            }

            for (unsigned index = 0; index < 4 && ok; ++index) {

                ok = ch32uf2_ch572_ready();

                if ( ok ) {

                    (void)R8_FLASH_DATA;

                }
            }

            if ( ok ) {

                *word = R32_FLASH_DATA;
                ok = ch32uf2_ch572_ready();

            }

        }

        R8_FLASH_CTRL = 0;
        SYS_SAFE_ACCESS(R8_GLOB_ROM_CFG = saved; );

        __asm__ volatile ("csrw mstatus, %0" : : "r" (status) : "memory");

        return ok;

    }

    static inline uint32_t ch32uf2_read_marker(void) {

        uint32_t marker;
        return ch32uf2_ch572_read_rom(&marker) ? marker : 0;

    }

    static inline bool ch32uf2_installed(void) {

        return ch32uf2_marker_valid(ch32uf2_read_marker());

    }

    // Changing ROM write permission must not execute from flash. The CH572
    // documented manual-boot sequence differs from the older CH58x reset flags.
    __attribute__((section(".highcode"), noinline))

    static void ch32uf2_ch572_reset(void) {

        __disable_irq();

        SYS_SAFE_ACCESS(
            // ch32fun defines CODE_WE as the combined 0xc0 programming mask.
            // Manual boot requires only bit 7, with DATA_WE (bit 6) cleared.
            R8_GLOB_ROM_CFG = (R8_GLOB_ROM_CFG | RB_ROM_CODE_WE) & ~RB_ROM_DATA_WE;
            R8_WDOG_COUNT = 0x80;
            R8_RST_WDOG_CTRL = RB_WDOG_INT_EN | RB_SOFTWARE_RESET;
            );

        for (;;) {
        }

    }

    static inline bool ch32uf2_enter(void) {

        if ( !ch32uf2_installed()) {

            return false;

        }

        ch32uf2_ch572_reset();

        return true;

    }

    #undef CH32UF2_RAM_CODE

    // The CH57x loader handles the reset window before starting CodeFlash.
    static inline void ch32uf2_init(void) {

    }
    
#elif (defined(CH571_CH573) && (MCU_PACKAGE == 3 || defined(CH573))) || defined(CH582_CH583) || defined(CH584_CH585) || defined(CH591_CH592)

    static inline uint32_t ch32uf2_read_marker(void) {

        return *(const volatile uint32_t*)0x0007dffcUL;

    }

    static inline bool ch32uf2_installed(void) {

        return ch32uf2_marker_valid(ch32uf2_read_marker());

    }

    static inline __attribute__((noreturn)) void ch32uf2_start_system_loader(bool force_entry) {

        __disable_irq();

        R8_USB_CTRL = 0;
        #if defined(CH584_CH585)
            R8_USB2_CTRL = USBHS_UD_RST_LINK | USBHS_UD_RST_SIE | USBHS_UD_CLR_ALL;
            R16_PIN_CONFIG &= ~(RB_PIN_USB_EN | RB_UDP_PU_EN | RB_PIN_USB2_EN);
        #else
            R16_PIN_ANALOG_IE &= ~(RB_PIN_USB_IE | RB_PIN_USB_DP_PU);
        #endif

        if ( force_entry ) {
            R8_GLOB_RESET_KEEP = CH32UF2_CH5XX_ENTRY_REQUEST;
        }

        __asm__ volatile ("li t0, 0x00078000\njr t0" ::: "t0", "memory");

        __builtin_unreachable();

    }

    static inline bool ch32uf2_enter(void) {

        if ( !ch32uf2_installed() ) {
            return false;
        }

        ch32uf2_start_system_loader(true);

    }

    static inline void ch32uf2_init(void) {

        // CodeFlash can start directly after a pin reset. Preserve the reset
        // reason and retained state so the system loader can count both taps.
        if ( (R8_RESET_STATUS & RB_RESET_FLAG) == RST_FLAG_MR && ch32uf2_installed() ) {
            ch32uf2_start_system_loader(false);
        }

    }
#else
    #error This target has no CH32UF2 loader entry support
#endif

// Read once before starting application USB. The value identifies the
// loader's connector/controller, including when USB1 or USB2 runs at FS.
static inline CH32UF2UsbPort ch32uf2_usb_port(void) {

    return ch32uf2_marker_port(ch32uf2_read_marker());

}
