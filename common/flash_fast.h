#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "ch32fun.h"

#if defined(CH32H41x) || defined(CH32V20x) || defined(CH32V30x) || defined(CH32V467) || defined(CH32X315)

#define CH32UF2_FLASH_FAST_PAGE_SIZE 256U

static inline __attribute__((always_inline)) bool ch32FlashFastWait(uint32_t busy) {

    __asm__ volatile ("fence iorw, iorw" ::: "memory");

    uint32_t remaining = 10000000;

    while (FLASH->STATR & busy) {

        if (!--remaining) {
            return false;
        }

    }

    #ifdef FLASH_STATR_PGERR
        return !(FLASH->STATR & (FLASH_STATR_WRPRTERR | FLASH_STATR_PGERR));
    #else
        return !(FLASH->STATR & FLASH_STATR_WRPRTERR);
    #endif

}

// The caller owns the flash transaction, unlocks both locks, and clears any
// prior errors. The destination is an aligned, erased application page and
// data points to one full page in RAM. Inline into a RAM-resident writer so
// programming cannot fetch code from the busy flash bank.
static inline __attribute__((always_inline)) bool ch32FlashFastWritePage(

    uint32_t address, const void *data, uint32_t idle_control) {

    if ((address & (CH32UF2_FLASH_FAST_PAGE_SIZE - 1)) || (FLASH->CTLR & (FLASH_CTLR_LOCK | FLASH_CTLR_FAST_LOCK))) {
        return false;
    }

    // The controller loads the page buffer through word stores. Wait for
    // WRBSY after each word and BSY after committing the entire page.
    const uint32_t write_busy = 1U << 1;
    const uint32_t program_control = idle_control | FLASH_CTLR_PAGE_PG;
    FLASH->CTLR = program_control;
    bool ok = ch32FlashFastWait(FLASH_STATR_BSY | write_busy);
    const uint8_t *bytes = (const uint8_t *)data;

    for (unsigned offset = 0; ok && offset < CH32UF2_FLASH_FAST_PAGE_SIZE; offset += 4) {

        uint32_t word = (uint32_t)bytes[offset] | ((uint32_t)bytes[offset + 1] << 8) |
                        ((uint32_t)bytes[offset + 2] << 16) | ((uint32_t)bytes[offset + 3] << 24);

        *(volatile uint32_t *)(address + offset) = word;

        ok = ch32FlashFastWait(write_busy);

    }

    if (ok) {

        FLASH->CTLR = program_control | FLASH_CTLR_PG_STRT;

        ok = ch32FlashFastWait(FLASH_STATR_BSY);

    }

    FLASH->CTLR = idle_control;
    
    return ok;
}

#endif
