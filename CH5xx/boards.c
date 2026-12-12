#include "../common/common.h"

#if CH32UF2_CH5XX_LOADER

// CH57x, CH58x and CH59x share the CodeFlash word protocol.

#include "board_api.h"
#include "../ch32fun/ch32uf2_timing.h"

#include <string.h>

#define CH32UF2_RAM_CODE __attribute__((section(".highcode"), noinline))

static uint8_t erased[CH32UF2_FLASH_SIZE / 4096 / 8 + 1];
static uint8_t written[CH32UF2_FLASH_SIZE / 256 / 8];
static volatile uint32_t reset_ticks;
static volatile bool reset_pending;
static bool flash_error;
static bool committed;

#if defined(CH585) && CH32UF2_USB_HS
    static uint16_t flash_clock;
    static uint8_t flash_config, flash_sck;
#endif

static uint32_t first_sector[4096 / sizeof(uint32_t)];
extern const uint8_t ch32uf2_recovery_ch5xx[];
extern const uint8_t ch32uf2_recovery_ch5xx_end[];
static void board_reset(void);

static uint32_t boot_ticks(void) {

    #if CH32UF2_CH571_573
        return -(uint32_t)SysTick->CNT;
    #elif CH32UF2_CH584_585
        return SysTick->CNTL;
    #else
        return SysTick->CNT;
    #endif

}

CH32UF2_RAM_CODE static void ready(void) {

    uint32_t timeout = 2000000;

    while ( R8_FLASH_CTRL & 0x80 ) {

        if ( !--timeout ) {

            flash_error = true;

            break;

        }

    }

}

CH32UF2_RAM_CODE static void out(uint8_t value) {

    ready();

    R8_FLASH_DATA = value;

}

CH32UF2_RAM_CODE static uint8_t in(void) {

    ready();

    return R8_FLASH_DATA;

}

CH32UF2_RAM_CODE static void command(uint8_t value) {

    R8_FLASH_CTRL = 0;
    R8_FLASH_CTRL = 5;
    __asm__ volatile ("nop\nnop" ::: "memory");
    R8_FLASH_DATA = value;

}

CH32UF2_RAM_CODE static void finish(void) {

    ready();

    R8_FLASH_CTRL = 0;

}

CH32UF2_RAM_CODE static void wait_write(void) {

    finish();

    uint32_t timeout = 200000;
    uint8_t status;

    do {

        command(5);

        in();

        status = in();

        finish();

        if ( !--timeout || flash_error ) {

            flash_error = true;

            break;

        }
        
    } while ( status & 1 );

}

CH32UF2_RAM_CODE static void address(uint8_t operation, uint32_t addr) {

    if ( operation != 0x0b ) {

        command(6);
        finish();

    }

    command(operation);
    out(addr >> 16);
    out(addr >> 8);
    out(addr);

    if ( operation == 0x0b ) {

        out(0);
        out(0);

    }

}

CH32UF2_RAM_CODE static uint8_t open_rom(uint8_t mode) {

    #if defined(CH585) && CH32UF2_USB_HS
        // Keep the ROM command interface at its validated 19.5 MHz rate.
        // USB runs at 78 MHz outside this RAM-only flash transaction.

        flash_clock = R16_CLK_SYS_CFG;
        flash_config = R8_FLASH_CFG;
        flash_sck = R8_FLASH_SCK;

        SYS_SAFE_ACCESS( R16_CLK_SYS_CFG = (flash_clock & ~0x1f) | 16; );
        SYS_SAFE_ACCESS( R8_FLASH_SCK = flash_sck | 0x10; R8_FLASH_CFG = 0x03; );

    #endif

    uint8_t saved = R8_GLOB_ROM_CFG;
    SYS_SAFE_ACCESS( R8_GLOB_ROM_CFG = mode; );
    R8_FLASH_CTRL = 4;

    command(0xff);
    out(0xff);

    finish();

    return saved;

}

CH32UF2_RAM_CODE static void close_rom(uint8_t saved) {

    finish();

    SYS_SAFE_ACCESS(R8_GLOB_ROM_CFG = saved; );

    #if defined(CH585) && CH32UF2_USB_HS
        SYS_SAFE_ACCESS(R8_FLASH_SCK = flash_sck; R8_FLASH_CFG = flash_config; );
        SYS_SAFE_ACCESS(R16_CLK_SYS_CFG = flash_clock; );
    #endif

    __asm__ volatile ("fence.i" ::: "memory");

}

CH32UF2_RAM_CODE static uint32_t read_word(void) {

    for (unsigned i = 0; i < 4; ++i) {
        in();
    }

    return R32_FLASH_DATA;

}

// Program one word through the ROM interface.
CH32UF2_RAM_CODE static void program_word(uint32_t value) {

    R32_FLASH_DATA = value;

    for (unsigned byte = 0; byte < 4; ++byte) {

        ready();

        R8_FLASH_CTRL = 0x15;

    }

}

CH32UF2_RAM_CODE static bool application_valid(void) {

    uint8_t saved = open_rom(RB_ROM_CTRL_EN);

    address(0x0b, 0);

    uint32_t entry = read_word();

    close_rom(saved);

    // The application startup begins with a 32-bit JAL x0 instruction.
    return !flash_error && (entry & 0xfff) == 0x06f;

}

CH32UF2_RAM_CODE static void erase_sector(uint32_t offset) {

    address(0x20, offset & ~4095u);

    wait_write();

}

CH32UF2_RAM_CODE static void program_page(uint32_t offset, const uint32_t* words) {

    if ( !flash_error ) {

        address(2, offset);

        for (unsigned i = 0; i < 64 && !flash_error; ++i) {

            program_word(words[i]);

        }

        wait_write();

    }

}

CH32UF2_RAM_CODE static void verify_page(uint32_t offset, const uint32_t* words) {

    address(0x0b, offset);

    for (unsigned i = 0; i < 64 && !flash_error; ++i) {

        if ( read_word() != words[i] ) {

            flash_error = true;

        }

    }
    
    finish();

}

CH32UF2_RAM_CODE static bool install_recovery(void) {

    uint32_t page[64] = {0};
    const unsigned size = ch32uf2_recovery_ch5xx_end - ch32uf2_recovery_ch5xx;

    if ( size > sizeof(page) ) {

        return false;

    }

    memcpy(page, ch32uf2_recovery_ch5xx, size);

    const uint8_t saved = open_rom(RB_ROM_CTRL_EN | RB_ROM_CODE_WE);

    address(0x0b, 0);

    bool identical = true;

    for (unsigned i = 0; i < size / sizeof(uint32_t) && identical; ++i) {
        identical = read_word() == page[i];
    }

    if ( !identical && !flash_error ) {

        finish();
        erase_sector(0);
        program_page(0, page);
        verify_page(0, page);

    }

    close_rom(saved);

    return !flash_error;

}

CH32UF2_RAM_CODE bool board_flash_write(uint32_t offset, const void* data, uint32_t length) {

    if ( length != 256 || (offset & 255) || offset > CH32UF2_FLASH_SIZE - 256 || flash_error ) {

        return false;

    }

    const uint32_t* words = data;
    const unsigned page = offset / 256;
    const unsigned sector = offset / 4096;
    const uint8_t bit = 1U << (page % 8);

    if ( committed ) {

        const uint8_t saved = open_rom(RB_ROM_CTRL_EN);

        verify_page(offset, words);
        close_rom(saved);

        return !flash_error;

    }

    if ( !offset && (words[0] & 0xfff) != 0x06f ) {

        return false;

    }

    if ( !(erased[0] & 1) ) {

        if ( !install_recovery() ) {

            return false;

        }

        erased[0] |= 1;

    }

    if ( !sector ) {

        memcpy(first_sector + offset / sizeof(uint32_t), data, length);

    } else {

        const uint8_t saved = open_rom(RB_ROM_CTRL_EN | RB_ROM_CODE_WE);

        if ( !(erased[sector / 8] & (1u << (sector % 8))) ) {

            erase_sector(offset);

            erased[sector / 8] |= 1u << (sector % 8);

        }

        if ( !(written[page / 8] & bit) ) {

            program_page(offset, words);

        }

        verify_page(offset, words);

        close_rom(saved);

    }

    if ( !flash_error ) {

        written[page / 8] |= bit;

    }

    return !flash_error;

}

CH32UF2_RAM_CODE bool board_commit_upload(void) {

    if ( committed ) {

        return true;

    }

    if ( flash_error || !(written[0] & 1) ) {

        return false;

    }

    const uint8_t saved = open_rom(RB_ROM_CTRL_EN | RB_ROM_CODE_WE);

    erase_sector(0);

    for (unsigned page = 1; page < 16 && !flash_error; ++page) {

        if ( written[page / 8] & (1U << (page % 8)) ) {

            const uint32_t* words = first_sector + page * 64;

            program_page(page * 256, words);
            verify_page(page * 256, words);

        }

    }
    if ( !flash_error ) {

        program_page(0, first_sector);
        verify_page(0, first_sector);

    }

    close_rom(saved);

    committed = !flash_error;

    return committed;

}

#if defined(CH585) && CH32UF2_USB_HS

    CH32UF2_RAM_CODE static void boot_clock_init(void) {
        // Boot flash needs the conservative serial-flash timing at 78 MHz.

        SYS_SAFE_ACCESS(R8_FLASH_SCK |= 0x10; R8_FLASH_CFG = 0x03; );
        SYS_SAFE_ACCESS(R16_CLK_SYS_CFG = CLK_SOURCE_HSE_PLL_78MHz; );

        __asm__ volatile ("fence.i" ::: "memory");

    }

#endif

void board_init(void) {

    #if CH32UF2_CH584_585
        // SystemInit selects the PLL but does not power it on for CH584/585.

        SYS_SAFE_ACCESS(R8_HFCK_PWR_CTRL |= RB_CLK_PLL_PON; );
        for (volatile unsigned settle = 0; settle < 4096; ++settle) {}

    #endif

    #if defined(CH585) && CH32UF2_USB_HS
        boot_clock_init();
    #else
        SystemInit();
    #endif

    SysTick->CTLR = 5; // Free-running HCLK counter; no interrupt.

    const uint8_t reset_reason = R8_RESET_STATUS & RB_RESET_FLAG;
    const uint8_t tap_pending = 0xd2;
    const uint8_t retained_request = R8_GLOB_RESET_KEEP;
    const bool second_tap = reset_reason == RST_FLAG_MR && retained_request == tap_pending;
    #if CH32UF2_CH5XX_PHYSICAL_BOOT
        const bool enter_loader = retained_request == CH32UF2_CH5XX_ENTRY_REQUEST;
    #else
        const bool enter_loader = reset_reason == RST_FLAG_SW;
    #endif
    R8_GLOB_RESET_KEEP = 0;

    // Manual software boot requests and interrupted uploads stay in UF2.
    // Otherwise the system loader owns the window before starting CodeFlash.
    if ( !enter_loader && application_valid() && !second_tap ) {

        R8_GLOB_RESET_KEEP = tap_pending;
        const uint32_t started_at = boot_ticks();

        while ( (uint32_t)(boot_ticks() - started_at) < (FUNCONF_SYSTEM_CORE_CLOCK / 1000) * CH32UF2_DOUBLE_TAP_MS ) {}

        R8_GLOB_RESET_KEEP = 0;

        board_reset();

    }

    // Keep debug accessible briefly after power-on so a programmer can halt
    // the core before USB takes the shared pins. This fixed-count loop runs
    // at the selected CPU clock, without relying on interrupts. The
    // power-of-two count keeps its instruction encoding small enough for
    // the 8 KiB boot region; it is a recovery window, not a USB timing delay.
    __asm__ volatile (
        "li t0, 1048576\n"
        "1: addi t0, t0, -1\n"
        "bnez t0, 1b\n"
        ::: "t0", "memory"
        );

}

void board_usb_prepare(void) {

    #if CH32UF2_CH584_585

        SYS_SAFE_ACCESS(R8_HFCK_PWR_CTRL |= RB_CLK_PLL_PON; );

        #if CH32UF2_USB_HS
            R8_USBHS_PLL_CTRL = USBHS_PLL_EN;
            R16_PIN_CONFIG |= RB_PIN_USB2_EN;
        #else
            R16_PIN_CONFIG |= RB_PIN_USB_EN;
        #endif

    #elif CH32UF2_CH5XX_PHYSICAL_BOOT
        R16_PIN_ANALOG_IE |= RB_PIN_USB_IE;

    #else
        // CH570/CH572 share PA0 and PA1 between USB and SWD.
        R16_PIN_ALTERNATE = (R16_PIN_ALTERNATE & ~RB_PIN_DEBUG_EN) | RB_PIN_USB_EN | RB_UDP_PU_EN;

    #endif

}

static void board_reset(void) {

    #if CH32UF2_CH584_585
        R8_USB2_CTRL = USBHS_UD_RST_LINK | USBHS_UD_RST_SIE | USBHS_UD_CLR_ALL;
        R16_PIN_CONFIG &= ~(RB_PIN_USB_EN | RB_UDP_PU_EN | RB_PIN_USB2_EN);

    #elif CH32UF2_CH5XX_PHYSICAL_BOOT
        R16_PIN_ANALOG_IE &= ~(RB_PIN_USB_IE | RB_PIN_USB_DP_PU);

    #else
        R16_PIN_ALTERNATE &= ~(RB_PIN_USB_EN | RB_UDP_PU_EN);
        
    #endif

    SYS_SAFE_ACCESS(R8_RST_WDOG_CTRL |= 1; );

    for (;;) { }

}

void board_finish_upload(void) {

    if ( committed && !reset_pending ) {

        reset_ticks = boot_ticks();
        reset_pending = true;

    }

}

void board_reset_upload(void) {

    if ( !committed ) {

        memset(erased, 0, sizeof(erased));
        memset(written, 0, sizeof(written));
        
        flash_error = false;

    }

}

void board_poll_reset(void) {

    if ( reset_pending && (uint32_t)(boot_ticks() - reset_ticks) >= (FUNCONF_SYSTEM_CORE_CLOCK / 1000) * CH32UF2_RESET_DELAY_MS ) {

        board_reset();

    }

}

#endif
