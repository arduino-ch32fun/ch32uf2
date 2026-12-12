#include "../common/common.h"

#if defined(CH32X03x)

// Keep the USB MMIO base in s1 across the foreground loop and USB ISR.
register unsigned long usb_base asm ("s1");

#include "ch32fun.h"
#include "../ch32fun/ch32uf2_reset_pin.h"
#include "../ch32fun/ch32uf2_timing.h"
#include "../common/boards.h"
#include "../common/uf2.h"
#include "../common/usb_strings.h"
#include "../common/usb_protocol.h"
#include "../common/usb_endpoint.h"

typedef struct __attribute__((packed)) {
    uint8_t type, request;
    uint16_t value, index, length;
} Setup;

typedef struct __attribute__((packed, may_alias)) {
    uint32_t signature, tag, bytes;
    uint8_t flags, lun, length, command[16];
} CBW;

typedef struct __attribute__((packed)) {
    uint32_t signature, tag, residue;
    uint8_t status;
} CSW;

typedef struct __attribute__((packed, aligned(4))) {
    uint32_t magic0, magic1, flags, address, payload, block, blocks, family;
    uint8_t data[476];
    uint32_t magic_end;
} UF2;

enum {
    BOT_COMMAND, BOT_READ, BOT_WRITE, BOT_CSW
};

#define usb_registers ((USBFS_TypeDef*)usb_base)

static uint8_t ep0[64] __attribute__((aligned(4)));
static uint8_t ep1[128] __attribute__((aligned(4)));
static uint8_t sector[512] __attribute__((aligned(4)));
static const uint8_t* control_data;
static uint16_t control_left;
static uint8_t pending_address;
static uint8_t bot_state;
static uint8_t packet;
static uint32_t lba;
static uint16_t sectors_left;
static CSW csw __attribute__((aligned(4)));
static uint16_t expected_blocks;
static uint16_t written_blocks;
static uint8_t written_map[32];
static uint8_t first_page[256] __attribute__((aligned(4)));
extern const uint8_t ch32uf2_recovery_system_reset[];
extern const uint8_t ch32uf2_recovery_system_reset_end[];
static uint8_t reset_pending;
static volatile uint32_t reset_deadline;

static __attribute__((noinline)) void delay_ms(unsigned milliseconds) {
    // Every loader delay is shorter than one wrap of the low counter word.

    const uint32_t start = SysTick->CNTL;
    const uint32_t duration = DELAY_MSEC_COUNT(milliseconds);

    while ((uint32_t)(SysTick->CNTL - start) < duration) { }
}

static void boot_application(void);

_Static_assert(__builtin_strlen(CH32UF2_VOLUME_LABEL) == 11, "FAT labels must be padded to 11 bytes");

static const char info[] =
    "CH32UF2\r\n"
    "Board-ID: " CH32UF2_BOARD_ID "\r\n"
    "URL: " CH32UF2_PROJECT_URL "\r\n";

static const uint8_t descriptors[] = {
    18, 1, 0, 2, 0, 0, 0, 64,
    CH32UF2_USB_VID & 0xff, CH32UF2_USB_VID >> 8, CH32UF2_USB_PID & 0xff, CH32UF2_USB_PID >> 8, 0, 1, 1, 2, 0, 1,
    9, 2, 32, 0, 1, 1, 0, 0x80, 50,
    9, 4, 0, 0, 2, 8, 6, 0x50, 0,
    7, 5, 1, 2, 64, 0, 0,
    7, 5, 0x81, 2, 64, 0, 0
};

static __attribute__((noinline, noclone, optimize("no-ivopts"))) void copy_bytes(uint8_t* to, const uint8_t* from, unsigned count) {

    while ( count-- ) {
        *to++ = *from++;
    }

}

static void clear_bytes(uint8_t* to, unsigned count) {

    while ( count-- ) {
        *to++ = 0;
    }

}

static void ep0_send(void) {

    unsigned count = control_left > 64 ? 64 : control_left;

    if ( count ) {

        copy_bytes(ep0, control_data, count);
        control_data += count;
        control_left -= count;

    }

    usb_registers->UEP0_TX_LEN = count;
    usb_registers->UEP0_CTRL_H &= ~(USBFS_UEP_T_RES_MASK | USBFS_UEP_R_RES_MASK);

}

static void ep0_status(void) {

    control_left = 0;
    usb_registers->UEP0_TX_LEN = 0;
    usb_registers->UEP0_CTRL_H = USBFS_UEP_T_TOG | USBFS_UEP_T_RES_ACK | USBFS_UEP_R_RES_ACK;

}

static void setup_request(void) {

    Setup* setup = (Setup*)ep0;
    control_data = 0;
    control_left = 0;
    usb_registers->UEP0_CTRL_H = USBFS_UEP_T_TOG | USBFS_UEP_T_RES_NAK | USBFS_UEP_R_TOG | USBFS_UEP_R_RES_NAK;

    if ( setup->type == USB_REQUEST_IN_DEVICE && setup->request == USB_REQUEST_GET_DESCRIPTOR ) {

        if ((setup->value >> 8) == USB_DESCRIPTOR_DEVICE ) {

            control_data = descriptors;
            control_left = 18;

        } else if ((setup->value >> 8) == USB_DESCRIPTOR_CONFIGURATION ) {

            control_data = descriptors + 18;
            control_left = 32;

        } else if ((setup->value >> 8) == USB_DESCRIPTOR_STRING ) {

            control_data = ch32uf2_usb_string(setup->value & 0xff);

            if ( control_data ) {

                control_left = control_data[0];

            }

        }

    } else if ( setup->type == USB_REQUEST_OUT_DEVICE && setup->request == USB_REQUEST_SET_ADDRESS ) {

        pending_address = setup->value;

        ep0_status();

        return;

    } else if ( setup->type == USB_REQUEST_OUT_CLASS_INTERFACE && setup->request == USB_REQUEST_BULK_RESET ) {

        bot_state = BOT_COMMAND;
        usb_registers->UEP1_TX_LEN = 0;
        usb_registers->UEP1_CTRL_H = USBFS_UEP_T_RES_NAK | USBFS_UEP_R_RES_ACK | USBFS_UEP_T_AUTO_TOG;

        ep0_status();

        return;

    } else if ((setup->type == USB_REQUEST_OUT_DEVICE && (setup->request == USB_REQUEST_CLEAR_FEATURE || setup->request == USB_REQUEST_SET_CONFIGURATION || setup->request == USB_REQUEST_SET_INTERFACE))) {

        ep0_status();

        return;

    } else if ( setup->type == USB_REQUEST_IN_CLASS_INTERFACE && setup->request == USB_REQUEST_GET_MAX_LUN ) {

        ep0[0] = 0;
        control_data = ep0;
        control_left = 1;

    } else if ( setup->type == USB_REQUEST_IN_DEVICE && setup->request == USB_REQUEST_GET_CONFIGURATION ) {

        ep0[0] = 1;
        control_data = ep0;
        control_left = 1;

    } else if ( setup->request == USB_REQUEST_GET_STATUS ) {

        ep0[0] = ep0[1] = 0;
        control_data = ep0;
        control_left = 2;

    }

    if ( control_left > setup->length ) {

        control_left = setup->length;

    }

    if ( control_data ) {

        ep0_send();

    } else {

        usb_registers->UEP0_CTRL_H = USBFS_UEP_T_TOG | USBFS_UEP_T_RES_STALL | USBFS_UEP_R_TOG | USBFS_UEP_R_RES_STALL;

    }

}

static void disk_read(uint32_t block) {

    clear_bytes(sector, 512);

    if ( !block ) {

        static const uint8_t bpb[] = {
            0xeb, 0x3c, 0x90, 'U', 'F', '2', ' ', ' ', ' ', ' ', ' ',
            0, 2, 1, 1, 0, 2, 64, 0, (uint8_t)CH32UF2_NUM_BLOCKS, CH32UF2_NUM_BLOCKS >> 8,
            0xf8, 32, 0, 1, 0, 1, 0,
            0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0, 0x29,
        };

        copy_bytes(sector, bpb, sizeof(bpb));
        copy_bytes(sector + 43, (const uint8_t*)CH32UF2_VOLUME_LABEL, 11);
        copy_bytes(sector + 54, (const uint8_t*)"FAT16   ", 8);

        __builtin_memcpy(sector + 510, &(const uint16_t){0xaa55}, 2);

    } else if ( block == 1 || block == 33 ) {

        __builtin_memcpy(sector, &(const uint32_t){0xfffffff8}, 4);
        __builtin_memcpy(sector + 4, &(const uint16_t){0xffff}, 2);

    } else if ( block == 65 ) {

        copy_bytes(sector, (const uint8_t*)CH32UF2_VOLUME_LABEL, 11);

        sector[11] = 0x08;

        copy_bytes(sector + 32, (const uint8_t*)"INFO_UF2TXT", 11);

        sector[43] = 0x20;
        sector[58] = 2;
        sector[60] = sizeof(info) - 1;

    } else if ( block == 69 ) {

        copy_bytes(sector, (const uint8_t*)info, sizeof(info) - 1);

    }

}

static __attribute__((noinline)) void send_bulk(const void* data, unsigned count) {
    copy_bytes(ep1 + 64, data, count);
    usb_registers->UEP1_TX_LEN = count;
    usb_registers->UEP1_CTRL_H = (usb_registers->UEP1_CTRL_H & ~(USBFS_UEP_T_RES_MASK | USBFS_UEP_R_RES_MASK)) | USBFS_UEP_T_RES_ACK | USBFS_UEP_R_RES_NAK | USBFS_UEP_T_AUTO_TOG;
}

static void send_packet(void) {
    send_bulk(sector + packet * 64, 64);
}

static void send_csw(void) {
    bot_state = BOT_CSW;
    send_bulk(&csw, sizeof(csw));
}

static void short_response(unsigned count) {
    if ( count > csw.residue ) {
        count = csw.residue;
    }

    csw.residue -= count;
    bot_state = BOT_READ;
    sectors_left = 0;
    packet = 8;
    send_bulk(sector, count);
}

static void scsi_command(const CBW* cbw) {

    const uint8_t* command = cbw->command;
    csw.signature = 0x53425355;
    csw.tag = cbw->tag;
    csw.residue = cbw->bytes;
    csw.status = BOT_STATUS_PASSED;

    if ( command[0] == SCSI_READ_10 || command[0] == SCSI_WRITE_10 ) {

        lba = ((uint32_t)command[2] << 24) | ((uint32_t)command[3] << 16) | ((uint32_t)command[4] << 8) | command[5];
        sectors_left = ((uint16_t)command[7] << 8) | command[8];
        packet = 0;
        bot_state = command[0] == SCSI_READ_10 ? BOT_READ : BOT_WRITE;

        if ( bot_state == BOT_READ ) {

            disk_read(lba);

            send_packet();

        } else {

            usb_registers->UEP1_CTRL_H = USBFS_UEP_R_RES_ACK | USBFS_UEP_T_RES_NAK | USBFS_UEP_T_AUTO_TOG;

        }

    } else if ( command[0] == SCSI_READ_CAPACITY_10 ) {

        clear_bytes(sector, 8);

        sector[0] = 0;
        sector[1] = 0;
        sector[2] = (CH32UF2_NUM_BLOCKS - 1) >> 8;
        sector[3] = (uint8_t)(CH32UF2_NUM_BLOCKS - 1);
        sector[4] = 0;
        sector[5] = 0;
        sector[6] = 2;
        sector[7] = 0;

        short_response(8);

    } else if ( command[0] == SCSI_READ_FORMAT_CAPACITIES ) {

        clear_bytes(sector, 12);

        sector[3] = 8;
        sector[6] = CH32UF2_NUM_BLOCKS >> 8;
        sector[7] = (uint8_t)CH32UF2_NUM_BLOCKS;
        sector[8] = 2;
        sector[10] = 2;

        short_response(12);

    } else if ( command[0] == SCSI_INQUIRY ) {

        clear_bytes(sector, 36);

        sector[1] = 0x80;
        sector[2] = sector[3] = 2;
        sector[4] = 31;

        copy_bytes(sector + 8, (const uint8_t*)"CH32    X035 UF2        1.0 ", 28);

        short_response(36);

    } else if ( command[0] == SCSI_REQUEST_SENSE ) {

        clear_bytes(sector, 18);

        sector[0] = 0x70;
        sector[7] = 10;

        short_response(18);

    } else if ( command[0] == SCSI_MODE_SENSE_6 ) {

        clear_bytes(sector, 4);

        sector[0] = 3;

        short_response(4);

    } else {

        send_csw();

    }

}

extern int x035_program(uint32_t address, const uint8_t* data);

static void accept_sector(void) {

    const UF2* block = (const UF2*)sector;

    if ( block->magic0 != CH32UF2_MAGIC_START0 || block->magic1 != CH32UF2_MAGIC_START1 || block->magic_end != CH32UF2_MAGIC_END ) {

        return;

    }

    if ( block->family != CH32UF2_FAMILY_ID
        || block->payload != 256
        || block->address != block->block * 256
        || block->block >= block->blocks
        || block->blocks > CH32UF2_FLASH_SIZE / 256
        || (expected_blocks && expected_blocks != block->blocks)
    ) {

        return;

    }

    if ( !expected_blocks ) {

        const unsigned size = ch32uf2_recovery_system_reset_end - ch32uf2_recovery_system_reset;

        if ( size > sizeof(first_page) ) {

            csw.status = BOT_STATUS_FAILED;

            return;

        }

        clear_bytes(first_page, sizeof(first_page));

        copy_bytes(first_page, ch32uf2_recovery_system_reset, size);

        if ( !x035_program(FLASH_BASE, first_page) ) {

            csw.status = BOT_STATUS_FAILED;

            return;

        }

        expected_blocks = block->blocks;

    }

    const uint8_t bit = 1U << (block->block & 7);
    uint8_t* slot = written_map + (block->block >> 3);

    if ( *slot & bit ) {

        return;

    }

    if ( !block->address ) {

        copy_bytes(first_page, block->data, sizeof(first_page));

    } else if ( !x035_program(FLASH_BASE + block->address, block->data) ) {

        csw.status = BOT_STATUS_FAILED;

        return;

    }

    *slot |= bit;
    if ( ++written_blocks == expected_blocks ) {

        expected_blocks = 0xffff;

        if ( x035_program(FLASH_BASE, first_page) ) {

            reset_pending = 1;

        } else {

            csw.status = BOT_STATUS_FAILED;

        }

    }

}

static void bulk_out(unsigned length) {

    if ( bot_state == BOT_COMMAND ) {

        const CBW* cbw = (const CBW*)ep1;

        if ( length == sizeof(CBW) && cbw->signature == 0x43425355 ) {
            scsi_command(cbw);
        }

    } else if ( bot_state == BOT_WRITE && length == 64 ) {

        copy_bytes(sector + packet * 64, ep1, 64);

        if ( ++packet == 8 ) {

            accept_sector();

            csw.residue -= 512;
            packet = 0;
            ++lba;

            if ( !--sectors_left ) {

                send_csw();

            }

        }

    }

}

static void bulk_in(void) {

    if ( bot_state == BOT_READ ) {

        if ( packet < 8 ) {

            csw.residue -= 64;

            if ( ++packet < 8 ) {

                send_packet();

            } else if ( --sectors_left ) {

                ++lba;
                packet = 0;

                disk_read(lba);

                send_packet();

            } else {

                send_csw();

            }

        } else {

            send_csw();

        }

    } else if ( bot_state == BOT_CSW ) {

        bot_state = BOT_COMMAND;
        usb_registers->UEP1_CTRL_H = USBFS_UEP_R_RES_ACK | USBFS_UEP_T_RES_NAK | USBFS_UEP_T_AUTO_TOG;

        if ( reset_pending ) {

            reset_deadline = SysTick->CNTL + (FUNCONF_SYSTEM_CORE_CLOCK / 8000) * CH32UF2_RESET_DELAY_MS;

        }

    }

}

static void usb_reset(void) {

    usb_registers->DEV_ADDR = 0;
    pending_address = 0;
    bot_state = BOT_COMMAND;
    usb_registers->UEP0_TX_LEN = usb_registers->UEP1_TX_LEN = 0;
    usb_registers->UEP0_CTRL_H = USBFS_UEP_T_RES_NAK | USBFS_UEP_R_RES_ACK;
    usb_registers->UEP1_CTRL_H = USBFS_UEP_T_RES_NAK | USBFS_UEP_R_RES_ACK | USBFS_UEP_T_AUTO_TOG;

}

__attribute__((interrupt, used, externally_visible)) void USBFS_IRQHandler(void) {

    uint16_t status = *(volatile uint16_t*)&usb_registers->INT_FG;

    if ( status & USB_IRQ_TRANSFER ) {

        unsigned token = (status >> 8) & USB_TOKEN_MASK;
        unsigned endpoint = (status >> 8) & USB_ENDPOINT_MASK;

        if ( token == USB_TOKEN_SETUP ) {

            setup_request();

        } else if ( token == USB_TOKEN_IN && endpoint == 0 ) {

            if ( control_left ) {

                usb_registers->UEP0_CTRL_H ^= USBFS_UEP_T_TOG;

                ep0_send();

            } else {

                if ( pending_address ) {

                    usb_registers->DEV_ADDR = pending_address;
                    pending_address = 0;

                }

                usb_registers->UEP0_CTRL_H = USBFS_UEP_R_RES_ACK | USBFS_UEP_T_RES_NAK;

            }

        } else if ( token == USB_TOKEN_OUT && endpoint == 1 ) {

            bulk_out(usb_registers->RX_LEN);

        } else if ( token == USB_TOKEN_IN && endpoint == 1 ) {

            bulk_in();

        }

        usb_registers->INT_FG = USB_IRQ_TRANSFER;

    } else if ( status & USB_IRQ_BUS_RESET ) {

        usb_reset();

        usb_registers->INT_FG = USB_IRQ_BUS_RESET;

    } else if ( status & (USB_IRQ_FIFO_OVERFLOW | USB_IRQ_HOST_SOF | USB_IRQ_SUSPEND) ) {

        usb_registers->INT_FG = status;

    }

}

static void start_usb(void) {

    RCC->APB2PCENR |= RCC_APB2Periph_AFIO | RCC_APB2Periph_GPIOC;
    RCC->APB1PCENR |= RCC_APB1Periph_PWR;
    RCC->AHBPCENR |= RCC_USBFS;
    usb_registers->BASE_CTRL = 0;
    usb_registers->UDEV_CTRL = 0;
    AFIO->CTLR &= ~(UDP_PUE_MASK | UDM_PUE_MASK | USB_IOEN);

    delay_ms(250);

    GPIOC->CFGXR = (GPIOC->CFGXR & ~0xff) | GPIO_CFGLR_IN_FLOAT | (GPIO_CFGLR_IN_PUPD << 4);
    GPIOC->BSXR = 2;
    PWR->CTLR |= PWR_CTLR_PLS_MODE3;

    delay_ms(1);

    usb_registers->BASE_CTRL = USBFS_UC_RESET_SIE | USBFS_UC_CLR_ALL;

    for (volatile unsigned delay = 0; delay < 100; ++delay) { }

    usb_registers->BASE_CTRL = 0;
    usb_registers->UEP4_1_MOD = 0xc0;
    usb_registers->UEP0_DMA = (uintptr_t)ep0;
    usb_registers->UEP1_DMA = (uintptr_t)ep1;
    usb_registers->INT_EN = USB_IRQ_TRANSFER | USB_IRQ_BUS_RESET;
    usb_registers->BASE_CTRL = USBFS_UC_INT_BUSY | USBFS_UC_DMA_EN | USBFS_UC_DEV_PU_EN;
    usb_registers->INT_FG = 0xff;

    usb_reset();

    NVIC_ClearPendingIRQ(USBFS_IRQn);

    NVIC_EnableIRQ(USBFS_IRQn);

    usb_registers->UDEV_CTRL = RB_UD_PD_DIS | RB_UD_PORT_EN;

    if ( PWR->CSR & PWR_CSR_PVDO ) {

        AFIO->CTLR = (AFIO->CTLR & ~(UDP_PUE_MASK | UDM_PUE_MASK)) | USB_PHY_V33 | UDP_PUE_1K5 | USB_IOEN;

    } else {

        AFIO->CTLR = (AFIO->CTLR & ~(UDP_PUE_MASK | UDM_PUE_MASK | USB_PHY_V33)) | UDP_PUE_10K | USB_IOEN;

    }

}

extern void x035_reset_to_flash(uint32_t boot_mode) __attribute__((noreturn));

static void boot_application(void) {

    __disable_irq();

    usb_registers->INT_EN = 0;
    usb_registers->UDEV_CTRL = 0;
    usb_registers->BASE_CTRL = 0;
    AFIO->CTLR &= ~(UDP_PUE_MASK | UDM_PUE_MASK | USB_IOEN);

    delay_ms(10);

    x035_reset_to_flash(0);

}

int main(void) {

    SystemInit();

    usb_base = USBFS_BASE;
    uint32_t* request = (uint32_t*)0x20004ff8;
    uint32_t first = *(volatile uint32_t*)FLASH_BASE;
    uint32_t request_magic = request[0];
    uint32_t request_inverse = request[1];

    if ((request_magic != 0x32465554 || request_inverse != ~0x32465554UL)
        #if CH32UF2_HAS_RESET_PIN
            && (request_magic != 0x44544632 || request_inverse != ~0x44544632UL)
        #endif
    ) {

        #if CH32UF2_HAS_RESET_PIN
            request[0] = 0x44544632;
            request[1] = ~0x44544632UL;
        #endif

        if ((first & 0x7f) == 0x6f && RCC->RSTSCKR != 0x10000000 ) {

            #if CH32UF2_HAS_RESET_PIN
                delay_ms(CH32UF2_DOUBLE_TAP_MS);
            #endif

            request[0] = request[1] = 0;

            boot_application();

        }

    }

    request[0] = request[1] = 0;
    RCC->RSTSCKR |= RCC_RMVF;

    start_usb();

    __enable_irq();

    for (;;) {

        const uint32_t deadline = reset_deadline;

        if ( deadline && (int32_t)(SysTick->CNTL - deadline) >= 0 ) {

            boot_application();

        }
        
    }

}

#endif
