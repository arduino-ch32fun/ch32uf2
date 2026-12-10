#include "../common/common.h"

#if defined(CH32V467)

#include "../common/loader_runtime.h"
#include "../common/board_api.h"
#include "../common/usb_device.h"
#include "../common/usb_hsi_calibration.h"
#include "../common/flash_fast.h"

namespace {

    constexpr uint32_t applicationBase = 0x08000000;
    constexpr uint32_t sectorSize = 4096;
    constexpr uint32_t blockSize = CH32UF2_FLASH_FAST_PAGE_SIZE;
    constexpr uint32_t flashErrors = FLASH_STATR_EOP | FLASH_STATR_WRPRTERR;
    static_assert(CH32UF2_FLASH_SIZE % sectorSize == 0, "Application flash must use whole erase sectors");
    bool erased[CH32UF2_FLASH_SIZE / sectorSize];
    uint32_t flashCapacity;
    bool healthy = true;
    bool started;
    bool committed;
    uint32_t firstSectorBlocks;
    alignas(4) uint8_t firstSector[sectorSize];

    // Absolute jump to the system entry. The non-JAL opcode selects recovery.
    constexpr uint32_t recoveryJump[] = {0x1fff82b7, 0x00028067};
    volatile uint32_t resetAt;

    // The linker copies this code into SRAM before the first operation.
    __attribute__((section(".uf2_flash"), noinline))
    bool programFlash(uint32_t address, const uint8_t *data, uint32_t size) {

        constexpr uint32_t locks = FLASH_CTLR_LOCK | FLASH_CTLR_FAST_LOCK;
        const uint32_t idle = FLASH->CTLR & FLASH_CTLR_SCKMOD;
        FLASH->STATR = flashErrors;

        if (!ch32FlashFastWait(FLASH_STATR_BSY)) {
            return false;
        }

        // Interrupt handlers reside in flash, including the system timer.
        FlashInterruptGuard guard;

        FLASH->KEYR = FLASH_KEY1;
        FLASH->KEYR = FLASH_KEY2;
        FLASH->MODEKEYR = FLASH_KEY1;
        FLASH->MODEKEYR = FLASH_KEY2;

        bool ok = !(FLASH->CTLR & locks);

        if (ok && !data) {

            FLASH->CTLR = idle | FLASH_CTLR_PER;
            FLASH->ADDR = address;
            FLASH->CTLR = idle | FLASH_CTLR_PER | FLASH_CTLR_STRT;

            ok = ch32FlashFastWait(FLASH_STATR_BSY);

        } else if (ok && size == blockSize) {

            ok = ch32FlashFastWritePage(address, data, idle);

        } else if (ok) {

            FLASH->CTLR = idle | FLASH_CTLR_PG;

            for (uint32_t offset = 0; ok && offset < size; offset += 2) {

                *reinterpret_cast<volatile uint16_t *>(address + offset) = uint16_t(data[offset]) | (uint16_t(data[offset + 1]) << 8);

                ok = ch32FlashFastWait(FLASH_STATR_BSY);

            }

        }

        FLASH->CTLR = idle | locks;

        __asm__ volatile ("fence.i" ::: "memory");

        return ok;

    }

    bool eraseSector(unsigned sector) {

        if (!erased[sector]) {
            erased[sector] = programFlash(applicationBase + sector * sectorSize, nullptr, 0);
        }

        return erased[sector];

    }

    bool writeApplication(uint32_t offset, const void* data, uint32_t size) {

        const uint32_t destination = applicationBase + offset;
        const auto* flash = reinterpret_cast<const void*>(destination);

        return memcmp(flash, data, size) == 0 || (programFlash(destination, static_cast<const uint8_t*>(data), size) && memcmp(flash, data, size) == 0);

    }

    bool waitForClock(uint32_t mask) {

        const uint32_t start = loaderMillis();

        while (!(RCC->CTLR & mask)) {

            if (uint32_t(loaderMillis() - start) >= 100) {
                return false;
            }

        }

        return true;

    }

    bool prepareUsbClock() {

        uint32_t reference;

        switch (CH32UF2_V467_HSE) {

            case 20000000:
                reference = RCC_USBHSPLLCLK_20M;
                break;

            case 24000000:
                reference = RCC_USBHSPLLCLK_24M;
                break;

            case 25000000:
                reference = RCC_USBHSPLLCLK_25M;
                break;

            case 32000000:
                reference = RCC_USBHSPLLCLK_32M;
                break;

            default:
                return false;

        }

        RCC->CTLR |= RCC_HSEON;
        uint32_t source = RCC_USBHSPLLSRC_HSE;

        if (!waitForClock(RCC_HSERDY)) {

            #if FUNCONF_USE_HSE || CH32UF2_USB_HSD_FORCE_FS
                return false;
            #else

                source = RCC_USBHSPLLSRC_HSI;
                reference = RCC_USBHSPLLCLK_20M;

            #endif

        }

        constexpr uint32_t clockSelection = RCC_USBHSPLLSRC | RCC_USBHSPLLCLK;
        RCC->CFGR2 = (RCC->CFGR2 & ~clockSelection) | source | reference;
        RCC->CTLR |= RCC_USBHSPLLON;

        if (!waitForClock(RCC_USBHSPLLRDY)) {
            return false;
        }

        RCC->CFGR2 |= CH32UF2_USB_UTMI_GATE;
        RCC->HBPCENR |= CH32UF2_USB_CLOCK_GATE;

        return true;

    }

}

extern "C" uint32_t board_flash_capacity() {

    return flashCapacity;

}

extern "C" bool board_flash_write(uint32_t address, const void* data, uint32_t length) {

    if (!healthy || length != blockSize || (address & (blockSize - 1)) || address >= flashCapacity) {
        return false;
    }

    if (committed) {
        return memcmp(reinterpret_cast<const void*>(applicationBase + address), data, length) == 0;
    }

    if (!address && (static_cast<const uint8_t*>(data)[0] & 0x7f) != 0x6f) {

        healthy = false;

        return false;
        
    }

    if (!started) {

        const auto* entry = reinterpret_cast<const void*>(applicationBase);
        started = memcmp(entry, recoveryJump, sizeof(recoveryJump)) == 0 || (eraseSector(0) && writeApplication(0, recoveryJump, sizeof(recoveryJump)));

        if (!started) {

            healthy = false;

            return false;

        }

    }

    if (address < sectorSize) {

        memcpy(firstSector + address, data, blockSize);

        firstSectorBlocks |= 1U << (address / blockSize);

        return true;

    }

    healthy = eraseSector(address / sectorSize) && writeApplication(address, data, length);
    
    return healthy;

}

extern "C" bool board_commit_upload() {

    if (committed) {
        return true;
    }

    erased[0] = false;
    healthy = healthy && (firstSectorBlocks & 1U) && eraseSector(0);

    for (uint32_t offset = blockSize; healthy && offset < sectorSize; offset += blockSize) {

        if (firstSectorBlocks & (1U << (offset / blockSize))) {
            healthy = writeApplication(offset, firstSector + offset, blockSize);
        }

    }

    committed = healthy && writeApplication(0, firstSector, blockSize);

    return committed;

}

extern "C" void board_finish_upload() {

    if (committed && !resetAt) {
        resetAt = loaderMillis() + CH32UF2_RESET_DELAY_MS;
    }

}

extern "C" void board_reset_upload() {

    if (!committed) {

        memset(erased, 0, sizeof(erased));

        firstSectorBlocks = 0;
        started = false;
        healthy = true;

    }

}

void loaderSetup() {

    // ESIG_FLACAP reports total CodeFlash in KiB, including wait-state flash.
    const uint32_t detected = *reinterpret_cast<const volatile uint16_t *>(0x1ffff7e0UL) * 1024U;
    
    if ( detected <= CH32UF2_FLASH_SIZE && detected % sectorSize == 0 ) {
        flashCapacity = detected;
    }

    if ( prepareUsbClock() ) {
        ch32uf2_usb_init();
    }

}

void loaderPoll() {

    #if CH32UF2_USB_HS_HSI_CALIBRATION
        ch32uf2_usb_hsi_service();
    #endif

    if (resetAt && int32_t(loaderMillis() - resetAt) >= 0) {
        NVIC_SystemReset();
    }

}

#endif
