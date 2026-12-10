#include "../common/common.h"

#if defined(CH32H417)

#include "../common/loader_runtime.h"

#include "../common/board_api.h"
#include "../common/usb_device.h"
#include "../common/usb_hsi_calibration.h"

#include "../common/flash_fast.h"

extern "C" const uint8_t ch32uf2_recovery_system_reset[];
extern "C" const uint8_t ch32uf2_recovery_system_reset_end[];

namespace {

    constexpr uint32_t app = 0x08000000 + CH32UF2_FLASH_APP_START;
    constexpr uint32_t capacity = CH32UF2_FLASH_SIZE;
    uint32_t pageSize;
    bool erased[capacity / 4096];
    bool healthy = true;
    bool started;
    bool committed;
    uint32_t firstSectorBlocks;
    alignas(4) uint8_t firstSector[8192];
    volatile uint32_t resetAt;

    struct FlashOperation {
        uint32_t address;
        const uint8_t* data;
        uint32_t size;
        bool erase;
    };

    __attribute__((section(".uf2_flash"), noinline))
    bool operate(const FlashOperation& operation) {

        if ( operation.address < app 
            || operation.address >= app + capacity
            || operation.size > app + capacity - operation.address
        ) {

            return false;

        }

        const uint32_t saved = FLASH->CTLR;

        if ((FLASH->STATR & 1) || (saved & 0x002f0037UL)) {

            return false;

        }

        FLASH->KEYR = FLASH_KEY1;
        FLASH->KEYR = FLASH_KEY2;
        FLASH->STATR = FLASH_STATR_EOP | FLASH_STATR_WRPRTERR;

        bool ok = !(FLASH->CTLR & FLASH_CTLR_LOCK);

        if ( operation.erase && ok ) {

            FLASH->CTLR = FLASH_CTLR_PER;
            FLASH->ADDR = operation.address;
            FLASH->CTLR |= FLASH_CTLR_STRT;

            ok = ch32FlashFastWait(FLASH_STATR_BSY);

            FLASH->CTLR = 0;

        } else if ( ok && operation.size == CH32UF2_FLASH_FAST_PAGE_SIZE ) {

            FLASH->MODEKEYR = FLASH_KEY1;
            FLASH->MODEKEYR = FLASH_KEY2;

            ok = ch32FlashFastWritePage(operation.address, operation.data, 0);

        } else if ( ok ) {

            // The temporary reset code uses standard halfword mode.
            FLASH->CTLR = FLASH_CTLR_PG;

            for (uint32_t i = 0; ok && i < operation.size; i += 2) {

                FLASH->STATR = FLASH_STATR_EOP;

                *reinterpret_cast<volatile uint16_t*>(operation.address + i) = uint16_t(operation.data[i]) | (uint16_t(operation.data[i + 1]) << 8);
                
                ok = ch32FlashFastWait(FLASH_STATR_BSY);

            }

            FLASH->CTLR = 0;

        }

        FLASH->CTLR = saved;
        __asm__ volatile ("fence.i" ::: "memory");

        const volatile uint8_t* readback = reinterpret_cast<const volatile uint8_t*>(operation.address);

        for (uint32_t i = 0; ok && i < operation.size; ++i) {
            ok = readback[i] == (operation.erase ? ((i & 1) ? 0xe3 : 0x39) : operation.data[i]);
        }

        return ok;

    }

    bool executeFlash(FlashOperation& operation) {
        FlashInterruptGuard guard;
        return operate(operation);
    }

    bool erasePage(unsigned index) {

        if ( erased[index] ) {

            return true;

        }

        FlashOperation operation = {app + index * pageSize, nullptr, pageSize, true};
        healthy = executeFlash(operation);

        erased[index] = healthy;
        return healthy;

    }

    bool writeApplication(uint32_t offset, const void* data, uint32_t length) {

        const uint32_t address = app + offset;
        if ( memcmp(reinterpret_cast<const void*>(address), data, length) == 0 ) {

            return true;

        }

        FlashOperation operation = {address, static_cast<const uint8_t*>(data), length, false};
        return executeFlash(operation);

    }

} // namespace

extern "C" bool board_flash_write(uint32_t address, const void* data, uint32_t length) {

    if ( !healthy
        || length != CH32UF2_FLASH_FAST_PAGE_SIZE
        || address < CH32UF2_FLASH_APP_START 
        || (address & (CH32UF2_FLASH_FAST_PAGE_SIZE - 1))
        || address - CH32UF2_FLASH_APP_START >= capacity
    ) {

        return false;

    }

    const uint32_t offset = address - CH32UF2_FLASH_APP_START;

    if ( committed ) {

        return memcmp(reinterpret_cast<const void*>(app + offset), data, length) == 0;

    }

    if ( !offset && (static_cast<const uint8_t*>(data)[0] & 0x7f) != 0x6f ) {

        healthy = false;
        return false;

    }

    if ( !started ) {

        uint8_t resetCode[128] __attribute__((aligned(4)));
        const uint32_t size = ch32uf2_recovery_system_reset_end - ch32uf2_recovery_system_reset;

        if ( size > sizeof(resetCode) ) {

            return false;

        }

        memcpy(resetCode, ch32uf2_recovery_system_reset, size);

        started = memcmp(reinterpret_cast<const void*>(app), resetCode, size) == 0 || (erasePage(0) && writeApplication(0, resetCode, size));
        
        if ( !started ) {

            healthy = false;
            return false;

        }

    }

    if ( offset < pageSize ) {

        memcpy(firstSector + offset, data, length);

        firstSectorBlocks |= 1U << (offset / CH32UF2_FLASH_FAST_PAGE_SIZE);

        return true;

    }

    healthy = erasePage(offset / pageSize) && writeApplication(offset, data, length);

    return healthy;

}

extern "C" bool board_commit_upload() {

    if ( committed ) {

        return true;

    }

    erased[0] = false;
    healthy = healthy && (firstSectorBlocks & 1U) && erasePage(0);

    for (uint32_t offset = CH32UF2_FLASH_FAST_PAGE_SIZE; healthy && offset < pageSize; offset += CH32UF2_FLASH_FAST_PAGE_SIZE) {

        if ( firstSectorBlocks & (1U << (offset / CH32UF2_FLASH_FAST_PAGE_SIZE)) ) {

            healthy = writeApplication(offset, firstSector + offset, CH32UF2_FLASH_FAST_PAGE_SIZE);

        }

    }

    committed = healthy && writeApplication(0, firstSector, CH32UF2_FLASH_FAST_PAGE_SIZE);

    return committed;

}

extern "C" void board_reset_upload() {

    if ( !committed ) {

        memset(erased, 0, sizeof(erased));

        firstSectorBlocks = 0;
        started = false;
        healthy = true;

    }

}

extern "C" void board_finish_upload() {

    if ( committed && !resetAt ) {

        resetAt = loaderMillis() + CH32UF2_RESET_DELAY_MS;

    }

}

static bool prepareUsbClock() {

    // USBFS divides the USB PLL by ten. USBHS prefers the 25 MHz crystal
    // and can calibrate the internal 25 MHz reference when it is absent.
    const uint32_t pllMask = RCC_USBHSPLLSRC | RCC_USBHSPLL_REFSEL | RCC_USBHSPLL_IN_DIV;
    uint32_t pllSource = RCC_USBHSPLLSRC_HSI;

    if ( CH32UF2_USB_HS || FUNCONF_USE_HSE ) {

        const uint32_t start = loaderMillis();
        RCC->CTLR |= RCC_HSEON;

        while ( !(RCC->CTLR & RCC_HSERDY) && loaderMillis() - start < 100 ) {
        }

        if ( RCC->CTLR & RCC_HSERDY ) {
            pllSource = RCC_USBHSPLLSRC_HSE;
        } else if ( FUNCONF_USE_HSE ) {
            return false;
        }

    }

    const uint32_t start = loaderMillis();

    if ( (RCC->CTLR & RCC_USBHS_PLLON) && (RCC->PLLCFGR2 & pllMask) != pllSource ) {

        // Keep an incompatible clock intact when another peripheral or the CPU owns it.
        if ( (RCC->HBPCENR & (RCC_HBPeriph_USBHS | RCC_HBPeriph_OTG_FS))
            || ((RCC->PLLCFGR & RCC_SYSPLL_SEL) == RCC_SYSPLL_USBHS)
            || ((RCC->CTLR & RCC_PLLON) && (RCC->PLLCFGR & RCC_PLLSRC) == RCC_PLLSRC_USBHS_PLL) ) {

                return false;

        }

        RCC->CTLR &= ~RCC_USBHS_PLLON;

        while ( RCC->CTLR & RCC_USBHS_PLLRDY ) {

            if ( loaderMillis() - start >= 100 ) {
                return false;
            }

        }

    }

    if ( !(RCC->CTLR & RCC_USBHS_PLLON) ) {

        RCC->PLLCFGR2 = (RCC->PLLCFGR2 & ~pllMask) | pllSource;
        RCC->CTLR |= RCC_USBHS_PLLON;

    }

    while ( !(RCC->CTLR & RCC_USBHS_PLLRDY) ) {

        if ( loaderMillis() - start >= 100 ) {
            return false;
        }
        
    }

    #if CH32UF2_USB_HS
        RCC->HB2PCENR |= RCC_HB2Periph_AFIO;
        AFIO->PCFR1 = (AFIO->PCFR1 & ~AFIO_PCFR1_SWJ_CFG) | AFIO_PCFR1_SWJ_CFG_2;
        RCC->CFGR0 |= RCC_UTMION;
        RCC->HBPCENR |= RCC_HBPeriph_USBHS;
    #else
        RCC->CFGR2 = (RCC->CFGR2 & ~(RCC_USBFSSRC | RCC_USBFSDIV)) | RCC_USBFSSRC | RCC_USBFSDIV_DIV10;
        RCC->HBPCENR |= RCC_HBPeriph_OTG_FS;
    #endif

    return true;

}

void loaderSetup() {

    pageSize = (*reinterpret_cast<volatile uint32_t*>(FLASH_CFGR0_BASE) & (1UL << 28)) ? 8192 : 4096;
    if ( prepareUsbClock() ) {
        ch32uf2_usb_init();
    }

}

void loaderPoll() {

    #if CH32UF2_USB_HS_HSI_CALIBRATION
        ch32uf2_usb_hsi_service();
    #endif

    if ( resetAt && int32_t(loaderMillis() - resetAt) >= 0 ) {

        NVIC_SystemReset();

    }

}

#endif
