#include "common.h"

#if defined(CH32V20x) || defined(CH32V30x)

// CH32V20x/V30x system-region CH32UF2 port using ch32fun registers.

#include "board_api.h"
#include "flash_fast.h"

static volatile uint32_t reboot_countdown;
static uint8_t application_entry_page[CH32UF2_FLASH_FAST_PAGE_SIZE] __attribute__((aligned(4)));
static bool recovery_installed;
static bool application_committed;

static const uint32_t application_flash_base = 0x08000000UL;

#if CH32UF2_VARIABLE_MEMORY

    static uint32_t flash_capacity;

    static uint32_t detect_flash_capacity(void) {

        const uint32_t options = FLASH->OBR;
        const uint16_t physical_kib = ESIG->CAP;
        const unsigned split = (options >> 8) & 3;

        #if defined(CH32V20x)
            const uint32_t active_kib = split < 2 ? 128 + 16 * split : 160;
        #else

            uint32_t active_kib = 192 + 32 * split;

            if ( split == 3 ) {
                active_kib = (options & 0x80) ? 288 : 128;
            }

        #endif

        if ( !physical_kib || physical_kib == UINT16_MAX || (options & FLASH_OBR_OPTERR) ) {
            return 0;
        }

        const uint32_t capacity = (active_kib < physical_kib ? active_kib : physical_kib) * 1024;

        return capacity < CH32UF2_FLASH_SIZE ? capacity : CH32UF2_FLASH_SIZE;

    }

    uint32_t board_flash_capacity(void) {

        return flash_capacity;

    }
    
#endif

// This code is copied to the application reset address. The absolute jump
// works through either flash alias and uses the same entry as BOOT0.
__asm__(
    ".pushsection .rodata.ch32uf2_recovery_jump,\"a\",@progbits\n"
    ".option push\n"
    ".option norvc\n"
    ".option norelax\n"
    ".balign 4\n"
    ".global ch32uf2_recovery_jump\n"
    ".hidden ch32uf2_recovery_jump\n"
    "ch32uf2_recovery_jump:\n"
    "lui t0, %hi(_start)\n"
    "jalr zero, %lo(_start)(t0)\n"
    ".option pop\n"
    ".popsection\n");

extern const uint32_t ch32uf2_recovery_jump[2];

void board_clock_reset(void) {

    // Entry from an application is not necessarily a hardware reset. ch32fun
    // SystemInit assumes the PLL is stopped; its source/multiplier cannot be
    // changed while that PLL is still supplying SYSCLK. Move onto HSI first.

    __disable_irq();

    SysTick->CTLR = 0;

    RCC->CTLR |= RCC_HSION;
    while ( !(RCC->CTLR & RCC_HSIRDY)) { }

    RCC->CFGR0 &= ~RCC_SW;
    while ( RCC->CFGR0 & RCC_SWS ) { }

    RCC->CTLR &= ~RCC_PLLON;
    while ( RCC->CTLR & RCC_PLLRDY ) { }

    EXTEN->EXTEN_CTR &= ~EXTEN_PLL_HSI_PRE;

}

void board_init(void) {

    // The entry assembly calls ch32fun SystemInit before reaching CH32UF2.
    // Disable QingKe hardware stacking: the handlers below use GCC's ordinary
    // machine interrupt ABI and must save their own registers.

    __asm__ volatile ("csrw 0x804, zero" ::: "memory");

    RCC->APB1PCENR |= RCC_APB1Periph_PWR | RCC_APB1Periph_BKP;
    PWR->CTLR |= PWR_CTLR_DBP;
    BKP->DATAR10 = 0;

    #if CH32UF2_VARIABLE_MEMORY
        flash_capacity = detect_flash_capacity();
    #endif

    __enable_irq();

}

void board_usb_prepare(void) {

    #if defined(CH32V20x) && CH32UF2_USB_BACKEND_FS
        // The V20x USBFS controller uses PB6/PB7.
        #if CH32UF2_USB_SHARED_DEBUG
            RCC->APB2PCENR |= RCC_APB2Periph_AFIO;
            AFIO->PCFR1 = (AFIO->PCFR1 & ~AFIO_PCFR1_SWJ_CFG) | AFIO_PCFR1_SWJ_CFG_DISABLE;
        #endif
        // Keep the system on HSI and divide the 96 MHz PLL to USB's 48 MHz.

        RCC->CFGR0 = (RCC->CFGR0 & ~RCC_USBPRE) | (1UL << 22);
        RCC->APB2PCENR |= RCC_APB2Periph_GPIOB;
        GPIOB->CFGLR = (GPIOB->CFGLR & ~0xff000000UL) | 0x44000000UL;
        RCC->AHBPCENR |= RCC_USBHD;
        // Reset the USBHD block before configuring its endpoints on cold recovery.
        const uint32_t usbhd_reset = 1UL << 12;
        RCC->AHBRSTR |= usbhd_reset;
        RCC->AHBRSTR &= ~usbhd_reset;

    #elif defined(CH32V30x)

        #if CH32UF2_USB_HS
            // The PHY uses a 4 MHz reference from the selected 8 MHz oscillator.
            // Select the crystal explicitly when using the 8 MHz HSE profile.
            #if defined(CH32UF2_HSE_VALUE) && CH32UF2_HSE_VALUE == 8000000UL
                const uint32_t usbhs_source = 0;
            #else
                const uint32_t usbhs_source = RCC_USBHSPLLSRC;
            #endif

            RCC->APB2PCENR |= RCC_APB2Periph_GPIOB;
            GPIOB->CFGLR = (GPIOB->CFGLR & ~0xff000000UL) | 0x44000000UL;
            RCC->CFGR2 = (RCC->CFGR2 & ~0xff000000UL) 
                | USBHS_PLL_SRC_PRE_DIV2
                | usbhs_source
                | USBHS_PLL_CKREF_4M
                | RCC_USBHSPLL
                | RCC_USBHSSRC;
            RCC->AHBPCENR |= RCC_USBHSEN;

        #else
            // Native OTG FS on PA11/PA12 uses the 96 MHz system PLL divided by two.

            RCC->CFGR0 = (RCC->CFGR0 & ~RCC_USBPRE) | (1UL << 22);
            RCC->APB2PCENR |= RCC_APB2Periph_GPIOA;
            GPIOA->CFGHR = (GPIOA->CFGHR & ~0x000ff000UL) | 0x00044000UL;
            RCC->AHBPCENR |= RCC_OTG_FSEN;
            RCC->AHBRSTR |= RCC_OTGFSRST;
            RCC->AHBRSTR &= ~RCC_OTGFSRST;

        #endif

    #else

        RCC->CFGR0 = (RCC->CFGR0 & ~RCC_USBPRE) | RCC_USBPRE_DIV2;
        RCC->APB2PCENR |= RCC_APB2Periph_GPIOA | RCC_APB2Periph_AFIO;

        // PA11/PA12 share debug pads on F8U6/G8R6. Release SWD there; on
        // packages with separate debug pads, WCH-Link remains usable during USB.
        #if CH32UF2_USB_SHARED_DEBUG
            AFIO->PCFR1 = (AFIO->PCFR1 & ~AFIO_PCFR1_SWJ_CFG) | AFIO_PCFR1_SWJ_CFG_DISABLE;
        #else
            AFIO->PCFR1 = (AFIO->PCFR1 & ~AFIO_PCFR1_SWJ_CFG) | AFIO_PCFR1_SWJ_CFG_JTAGDISABLE;
        #endif

        GPIOA->CFGHR = (GPIOA->CFGHR & ~0x000ff000UL) | 0x00044000UL;
        RCC->APB1PCENR |= RCC_APB1Periph_USB;

    #endif

}

void board_finish_upload(void) {

    if ( reboot_countdown ) {

        return;

    }

    // Keep servicing USB while the host flushes FAT and directory metadata.
    reboot_countdown = CH32UF2_RESET_DELAY_MS;

    SysTick->CTLR = 0;
    SysTick->SR = 0;
    SysTick->CNT = 0;
    SysTick->CMP = FUNCONF_SYSTEM_CORE_CLOCK / 1000 - 1;
    NVIC_EnableIRQ(SysTick_IRQn);
    SysTick->CTLR = 15;

}

__attribute__((interrupt, used)) void SysTick_Handler(void) {

    SysTick->SR = 0;

    if ( reboot_countdown && --reboot_countdown == 0 ) {

        NVIC_SystemReset();

    }

}

static __attribute__((section(".highcode"), noinline)) bool write_flash_page(uint32_t address, const void* data) {

    // The hidden boot region shares the flash controller with user flash.
    // Fetching the next instruction there during a fast erase can fault.
    // Startup copies this function into SRAM. Mask interrupts
    // until programming finishes so their flash-resident handlers cannot run.
    uint32_t interrupt_state;
    __asm__ volatile ("csrrci %0, mstatus, 8" : "=r" (interrupt_state) :: "memory");

    const uint32_t previous_control = FLASH->CTLR;
    const uint32_t read_settings = previous_control & 0x03000000UL;

    FLASH->KEYR = FLASH_KEY1;
    FLASH->KEYR = FLASH_KEY2;
    FLASH->MODEKEYR = FLASH_KEY1;
    FLASH->MODEKEYR = FLASH_KEY2;
    FLASH->STATR = 0x34;
    FLASH->CTLR = read_settings | 0x00020000UL;
    FLASH->ADDR = address;
    FLASH->CTLR |= FLASH_CTLR_STRT;

    bool ok = ch32FlashFastWait(FLASH_STATR_BSY);
    
    FLASH->CTLR = read_settings;

    if ( ok ) {

        ok = ch32FlashFastWritePage(address, data, read_settings);

    }

    FLASH->CTLR = read_settings | FLASH_CTLR_LOCK | FLASH_CTLR_FAST_LOCK;
    __asm__ volatile ("fence.i" ::: "memory");

    if ( interrupt_state & 8U ) {

        __asm__ volatile ("csrsi mstatus, 8" ::: "memory");

    }

    return ok && memcmp((const void*)address, data, CH32UF2_FLASH_FAST_PAGE_SIZE) == 0;

}

static bool install_recovery_page(void) {

    uint32_t page[CH32UF2_FLASH_FAST_PAGE_SIZE / sizeof(uint32_t)] = {0};
    memcpy(page, ch32uf2_recovery_jump, sizeof(ch32uf2_recovery_jump));

    return memcmp((const void*)application_flash_base, page, sizeof(page)) == 0 ||
           write_flash_page(application_flash_base, page);

}

bool board_flash_write(uint32_t address, const void* data, uint32_t length) {

    const uint32_t capacity = board_flash_capacity();

    if ( address >= application_flash_base && address < application_flash_base + capacity ) {

        address -= application_flash_base;

    }

    if ( length != CH32UF2_FLASH_FAST_PAGE_SIZE || (address & (CH32UF2_FLASH_FAST_PAGE_SIZE - 1)) || address >= capacity ) {

        return false;

    }

    if ( application_committed ) {

        return memcmp((const void*)(application_flash_base + address), data, length) == 0;

    }

    // Install the jump before accepting any page, even if block zero arrives last.
    if ( !recovery_installed ) {

        recovery_installed = install_recovery_page();

        if ( !recovery_installed ) {

            return false;

        }

    }

    if ( address == 0 ) {

        memcpy(application_entry_page, data, sizeof(application_entry_page));

        return true;

    }

    return write_flash_page(application_flash_base + address, data);

}

bool board_commit_upload(void) {

    if ( !application_committed ) {

        application_committed = write_flash_page(application_flash_base, application_entry_page);
        
        if ( !application_committed ) {

            recovery_installed = install_recovery_page();

        }

    }

    return application_committed;

}

#endif
