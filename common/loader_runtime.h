#pragma once

#include "ch32fun.h"

// The standalone H417 loader starts only V3F.
class FlashInterruptGuard {

    public:
        FlashInterruptGuard() {
            __asm__ volatile ("csrrc %0, mstatus, %1" : "=r" (status) : "r" (0x88) : "memory");
        }

        ~FlashInterruptGuard() {
            __asm__ volatile ("csrw mstatus, %0" :: "r" (status) : "memory");
        }

    private:
        uint32_t status;

};

uint32_t loaderMillis();
void loaderSetup();
void loaderPoll();
