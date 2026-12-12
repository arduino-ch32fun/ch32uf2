#include "../common/common.h"

#if defined(CH32V10x)

// CH32V103 system-region USB and UF2 loader.
register unsigned long usb_base asm ("s1");

#include "ch32fun.h"
#include "../common/boards.h"

static_assert(__builtin_strlen(CH32UF2_VOLUME_LABEL) == 11, "FAT labels must be padded to 11 bytes");

enum {
    USB_OUT_ENDPOINT = 1,
    USB_IN_ENDPOINT = 2,
};

enum {
    USB_FS_BASE = 0x40023400,
    USB_CONTROL_REG = 0x00,
    USB_PORT_CONTROL_REG = 0x01,
    USB_INTERRUPT_ENABLE_REG = 0x02,
    USB_ADDRESS_REG = 0x03,
    USB_INTERRUPT_FLAGS_REG = 0x06,
    USB_RX_LENGTH_REG = 0x08,
    USB_ENDPOINT_4_1_MODE_REG = 0x0c,
    USB_ENDPOINT_2_3_MODE_REG = 0x0d,
    USB_ENDPOINT_0_DMA_REG = 0x10,
    USB_ENDPOINT_1_DMA_REG = 0x14,
    USB_ENDPOINT_2_DMA_REG = 0x18,
    USB_ENDPOINT_0_TX_LENGTH_REG = 0x30,
    USB_ENDPOINT_0_CONTROL_REG = 0x32,
    USB_ENDPOINT_1_CONTROL_REG = 0x36,
    USB_ENDPOINT_2_TX_LENGTH_REG = 0x38,
    USB_ENDPOINT_2_CONTROL_REG = 0x3a,
};

// Using the fixed register keeps the MMIO base out of each endpoint operation.
static __attribute__((always_inline)) inline volatile uint8_t &usb_register8(unsigned offset) {
    return *reinterpret_cast<volatile uint8_t*>(usb_base + offset);
}

static __attribute__((always_inline)) inline volatile uint16_t &usb_register16(unsigned offset) {
    return *reinterpret_cast<volatile uint16_t*>(usb_base + offset);
}

// A halfword store truncates the value in hardware. Keep GCC from emitting
// an additional zero-extension before stores to DMA and length registers.
static __attribute__((always_inline)) inline void usb_store16(unsigned offset, uintptr_t value) {
    __asm__ volatile ("sh %0, %1(%2)" :: "r"(value), "i"(offset), "r"(usb_base) : "memory");
}

// The whole loader can run from system flash, its boot alias, or an SRAM copy.
// Form the address from the linked distance to the constant. Prevent the
// linker from replacing it with an absolute address in the boot alias.

#define CH32UF2_BOOT_ADDRESS(pointer) ({ \
        const uint8_t* address; \
        __asm__ (".option push\n\t.option norelax\n" \
                 "1: auipc %0, %%pcrel_hi(%1)\n\taddi %0, %0, %%pcrel_lo(1b)\n\t.option pop" \
                 : "=r" (address) : "i" (pointer)); \
        address; \
    })

#include "../common/uf2.h"
#include "../common/usb_protocol.h"
#include "../common/usb_endpoint.h"
#include "../common/usb_strings.h"

typedef struct __attribute__((packed)) {
    uint8_t type, request;
    uint16_t value, index, length;
} Setup;

typedef struct __attribute__((packed)) {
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
    BOT_COMMAND,
    BOT_READ,
    BOT_WRITE,
    BOT_CSW
};

static uint8_t ep0[64] __attribute__((aligned(4)));
static uint8_t sector[512] __attribute__((aligned(4)));
static uint8_t pending_address;
static uint8_t configuration;
static uint8_t bot_state;
static uint8_t packet;
static uint32_t lba;
static uint16_t sectors_left;
static CBW cbw __attribute__((aligned(4)));
static CSW csw __attribute__((aligned(4)));
// -1: image verified, awaiting CSW ACK. Below -1: USB grace-period countdown.
static int32_t expected_blocks;
static uint16_t written_blocks;
static uint8_t written_map[32];
static constexpr unsigned flash_sector_size = 1024;
static bool erased_sectors[CH32UF2_FLASH_SIZE / flash_sector_size];
static uint8_t first_sector[flash_sector_size] __attribute__((aligned(4)));

#define CH32UF2_USB_ALWAYS_INLINE static __attribute__((always_inline)) inline

CH32UF2_USB_ALWAYS_INLINE void port_configure(void) {

    // A new configuration starts both bulk endpoints at DATA0.
    usb_register8(USB_ENDPOINT_1_CONTROL_REG) = 0;
    usb_register8(USB_ENDPOINT_2_CONTROL_REG) = 0;

}

CH32UF2_USB_ALWAYS_INLINE void port_bot_reset(void) {

    usb_store16(USB_ENDPOINT_2_TX_LENGTH_REG, 0);
    usb_register8(USB_ENDPOINT_2_CONTROL_REG) = (usb_register8(USB_ENDPOINT_2_CONTROL_REG) & RB_UEP_T_TOG) | RB_UEP_AUTO_TOG | UEP_T_RES_NAK;
    usb_store16(USB_ENDPOINT_1_DMA_REG, (uintptr_t)&cbw);
    usb_register8(USB_ENDPOINT_1_CONTROL_REG) = (usb_register8(USB_ENDPOINT_1_CONTROL_REG) & RB_UEP_R_TOG) | RB_UEP_AUTO_TOG | UEP_R_RES_ACK;

}

CH32UF2_USB_ALWAYS_INLINE void port_ep0_send(unsigned count) {

    usb_store16(USB_ENDPOINT_0_TX_LENGTH_REG, count);
    usb_register8(USB_ENDPOINT_0_CONTROL_REG) &= ~(MASK_UEP_T_RES | MASK_UEP_R_RES);

}

CH32UF2_USB_ALWAYS_INLINE void port_ep0_status(void) {

    usb_store16(USB_ENDPOINT_0_TX_LENGTH_REG, 0);
    usb_register8(USB_ENDPOINT_0_CONTROL_REG) = RB_UEP_T_TOG | UEP_T_RES_ACK | UEP_R_RES_ACK;

}

CH32UF2_USB_ALWAYS_INLINE void port_ep0_setup(void) {

    usb_register8(USB_ENDPOINT_0_CONTROL_REG) = RB_UEP_T_TOG | UEP_T_RES_NAK | RB_UEP_R_TOG | UEP_R_RES_NAK;

}

// Keep one register sequence for sector data, short replies, and BOT status.
static __attribute__((noinline)) void port_bulk_send(const void* data, unsigned length) {

    usb_store16(USB_ENDPOINT_2_DMA_REG, (uintptr_t)data);
    usb_store16(USB_ENDPOINT_2_TX_LENGTH_REG, length);
    usb_register8(USB_ENDPOINT_2_CONTROL_REG) = (usb_register8(USB_ENDPOINT_2_CONTROL_REG) & RB_UEP_T_TOG) | RB_UEP_AUTO_TOG | UEP_T_RES_ACK;

}

CH32UF2_USB_ALWAYS_INLINE void port_bulk_receive(void* data) {

    usb_store16(USB_ENDPOINT_1_DMA_REG, (uintptr_t)data);

}

static bool port_flash_page(uint32_t address, const uint8_t* data, unsigned length);

static __attribute__((always_inline)) inline void port_flash_begin(void);
extern "C" const uint8_t v103_recovery[];
extern "C" bool v103_program(uint32_t address, const uint8_t* data, unsigned length);


static const uint8_t descriptors[] __attribute__((aligned(1))) = {
    18, 1, 0, 2, 0, 0, 0, 64,
    CH32UF2_USB_VID & 0xff, CH32UF2_USB_VID >> 8, CH32UF2_USB_PID & 0xff, CH32UF2_USB_PID >> 8, 0, 1, 1, 2, 0, 1,
    9, 2, 32, 0, 1, 1, 0, 0x80, 50,
    9, 4, 0, 0, 2, 8, 6, 0x50, 0,
    7, 5, USB_OUT_ENDPOINT, 2, 64, 0, 0,
    7, 5, 0x80 | USB_IN_ENDPOINT, 2, 64, 0, 0,
};

// Share the copy loop and keep pointer increments instead of indexed loads.
static __attribute__((noinline, noclone, optimize("no-ivopts"))) void copy_bytes(uint8_t* to, const uint8_t* from, unsigned count) {

    if ( count ) {

        do {
            *to++ = *from++;
        } while ( --count );

    }

}

static __attribute__((noinline, noclone)) void clear_sector(unsigned count) {

    while ( count ) {

        count -= 4;

        *(uint32_t*)(sector + count) = 0;

    }

}

// Also gives the host time to observe USB detachment before restarting.
static __attribute__((noinline)) void usb_detach(void) {
    usb_register8(USB_CONTROL_REG) = RB_UC_RESET_SIE | RB_UC_CLR_ALL;
    uint32_t delay = 0x01100000;
    __asm__ volatile ("1: addi %0, %0, -1\n\tbnez %0, 1b" : "+r" (delay));
}

static void bot_reset(void) {

    bot_state = BOT_COMMAND;

    port_bot_reset();

}

static void setup_request(void) {

    Setup* setup = (Setup*)ep0;

    // Every supported reply fits in one 64-byte control packet.
    unsigned count = 0;
    const uint8_t* response = ep0;

    port_ep0_setup();

    if ( setup->request == USB_REQUEST_GET_DESCRIPTOR ) {

        response = CH32UF2_BOOT_ADDRESS(descriptors);

        if ((setup->value >> 8) == USB_DESCRIPTOR_DEVICE ) {

            count = 18;

        } else if ((setup->value >> 8) == USB_DESCRIPTOR_CONFIGURATION ) {

            response += 18;
            count = 32;

        } else if ((setup->value >> 8) == USB_DESCRIPTOR_STRING ) {

            response = ch32uf2_usb_string(setup->value & 0xff);

            if ( response ) {

                count = response[0];

            }

        }

    } else if ( setup->request == USB_REQUEST_SET_ADDRESS ) {

        pending_address = setup->value;

        port_ep0_status();

        return;

    } else if ( !(setup->type & USB_REQUEST_DIRECTION_IN) ) {

        if ( setup->request == USB_REQUEST_SET_CONFIGURATION ) {

            configuration = setup->value;

            port_configure();

        }

        bot_reset();

        port_ep0_status();

        return;

    } else {

        ep0[0] = setup->request == USB_REQUEST_GET_CONFIGURATION ? configuration : 0;
        ep0[1] = 0;
        count = setup->request == USB_REQUEST_GET_STATUS ? 2 : 1;

    }

    if ( count > setup->length ) {

        count = setup->length;

    }

    copy_bytes(ep0, response, count);

    port_ep0_send(count);

}

static void disk_read(uint32_t block) {

    clear_sector(512);

    if ( !block ) {

        static const uint8_t bpb[] __attribute__((aligned(1))) = {
            0xeb, 0x3c, 0x90, 'U', 'F', '2', ' ', ' ', ' ', ' ', ' ',
            0, 2, 1, 1, 0, 2, 64, 0, uint8_t(CH32UF2_NUM_BLOCKS), CH32UF2_NUM_BLOCKS >> 8,
            0xf8, 32, 0, 1, 0, 1, 0,
        };

        copy_bytes(sector, CH32UF2_BOOT_ADDRESS(bpb), sizeof(bpb));

        *(uint16_t*)(sector + 510) = 0xaa55;

    } else if ( block == 1 || block == 33 ) {

        *(uint32_t*)sector = 0xfffffff8;
        *(uint16_t*)(sector + 4) = 0xffff;

    } else if ( block == 65 ) {

        copy_bytes(sector, CH32UF2_BOOT_ADDRESS(CH32UF2_VOLUME_LABEL), 11);
        sector[11] = 0x08;

    }

}

static void send_packet(void) {

    port_bulk_send(sector + packet * 64, 64);

}

static void send_csw(void) {

    bot_state = BOT_CSW;

    port_bulk_send(&csw, sizeof(csw));

}

static void short_response(unsigned count) {

    bot_state = BOT_READ;
    sectors_left = 0;
    packet = 8;

    port_bulk_send(sector, count);

}

static void scsi_command(void) {

    const uint8_t* command = cbw.command;
    csw.signature = 0x53425355;
    csw.tag = cbw.tag;
    csw.residue = 0;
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

            port_bulk_receive(sector);

        }

    } else if ( command[0] == SCSI_READ_CAPACITY_10 ) {

        clear_sector(8);

        sector[2] = (CH32UF2_NUM_BLOCKS - 1) >> 8;
        sector[3] = (uint8_t)(CH32UF2_NUM_BLOCKS - 1);
        sector[6] = 2;

        short_response(8);

    } else if ( command[0] == SCSI_INQUIRY ) {

        clear_sector(36);

        sector[1] = 0x80;
        sector[2] = sector[3] = 2;
        sector[4] = 31;

        short_response(36);

    } else if ( command[0] == SCSI_REQUEST_SENSE ) {

        clear_sector(20);

        sector[0] = 0x70;
        sector[7] = 10;

        short_response(18);

    } else if ( command[0] == SCSI_MODE_SENSE_6 ) {

        clear_sector(4);

        sector[0] = 3;

        short_response(4);

    } else {

        send_csw();

    }

}

static void accept_sector(void) {

    UF2* uf2 = (UF2*)sector;

    if ( uf2->magic0 != CH32UF2_MAGIC_START0 || uf2->magic1 != CH32UF2_MAGIC_START1 || uf2->magic_end != CH32UF2_MAGIC_END ) {

        return;

    }

    if ( uf2->family != CH32UF2_FAMILY_ID
        || uf2->payload != 256
        || uf2->address != uf2->block * 256
        || uf2->block >= uf2->blocks
        || uf2->blocks > CH32UF2_FLASH_SIZE / 256
        || (expected_blocks && expected_blocks != uf2->blocks) 
    ) {

        return;

    }

    if ( !expected_blocks ) {

        port_flash_begin();

        unsigned recovery_size;

        __asm__ ("addi %0, zero, %%lo(v103_recovery_size)" : "=r"(recovery_size));

        if ( !port_flash_page(0, CH32UF2_BOOT_ADDRESS(v103_recovery), recovery_size) ) {

            csw.status = BOT_STATUS_FAILED;

            return;

        }

        expected_blocks = uf2->blocks;

    }

    const uint8_t bit = 1U << (uf2->block & 7);
    uint8_t* slot = written_map + (uf2->block >> 3);

    if ( *slot & bit ) {

        return;

    }

    if ( uf2->address < sizeof(first_sector) ) {

        copy_bytes(first_sector + uf2->address, uf2->data, 256);

    } else if ( !port_flash_page(uf2->address, uf2->data, 256) ) {

        csw.status = BOT_STATUS_FAILED;

        return;

    }

    *slot |= bit;

    if ( ++written_blocks == uf2->blocks ) {

        erased_sectors[0] = false;
        const unsigned length = uf2->blocks < 4 ? uf2->blocks * 256 : sizeof(first_sector);

        if ( (first_sector[0] & 0x7f) != 0x6f || !port_flash_page(0, first_sector, length) ) {

            csw.status = BOT_STATUS_FAILED;
        } else {
            expected_blocks = -1;
        }

    }

}

static void bulk_out(unsigned length) {

    if ( bot_state == BOT_COMMAND ) {

        if ( length == sizeof(CBW) && cbw.signature == 0x43425355 ) {

            scsi_command();

        }

    } else if ( bot_state == BOT_WRITE && length == 64 ) {

        if ( ++packet == 8 ) {

            accept_sector();
            
            packet = 0;
            ++lba;

            if ( !--sectors_left ) {

                send_csw();

            } else {

                port_bulk_receive(sector);

            }

        } else {

            port_bulk_receive(sector + packet * 64);

        }

    }

}

static void bulk_in(void) {

    if ( bot_state == BOT_READ ) {

        if ( packet < 8 ) {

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

        // Start once after the final CSW ACK; host polling must not postpone reboot.
        if ( expected_blocks == -1 ) {
            // Count polling passes to keep the restart path within 2 KiB.
            expected_blocks = -(1 << 22);
        }

        bot_reset();

    }

}

static void clock_init(void) {

    // A later upload restart must not inherit a recovery-entry reset tap.
    RCC->RSTSCKR |= RCC_RMVF;

    EXTEN->EXTEN_CTR |= EXTEN_PLL_HSI_PRE;
    RCC->CFGR0 = 0x001c0400;
    RCC->CTLR = (RCC->CTLR & ~RCC_HSITRIM) | (16 << 3) | RCC_HSION | RCC_PLLON;
    FLASH->ACTLR = FLASH_ACTLR_PRFTBE | FLASH_ACTLR_LATENCY_1;
    while ( !(RCC->CTLR & RCC_PLLRDY)) { }

    RCC->CFGR0 |= RCC_SW_PLL;
    while ((RCC->CFGR0 & RCC_SWS) != 0x08 ) { }

}

static bool port_flash_page(uint32_t address, const uint8_t* data, unsigned length) {

    bool& erased = erased_sectors[address / flash_sector_size];

    if ( !erased ) {

        FLASH->STATR = 0x34;
        FLASH->CTLR = FLASH_CTLR_PER;
        FLASH->ADDR = 0x08000000UL + (address & ~(flash_sector_size - 1));
        FLASH->CTLR = FLASH_CTLR_PER | FLASH_CTLR_STRT;
        while ( FLASH->STATR & FLASH_STATR_BSY ) { }

        if ( FLASH->STATR & FLASH_STATR_WRPRTERR ) {

            return false;

        }

        erased = true;

    }

    return v103_program(0x08000000UL + address, data, length);

}

static __attribute__((always_inline)) inline void port_flash_begin(void) {

    FLASH->KEYR = FLASH_KEY1;
    FLASH->KEYR = FLASH_KEY2;

}

static void usb_reset(void) {

    usb_register8(USB_ADDRESS_REG) = 0;
    pending_address = 0;
    configuration = 0;

    usb_store16(USB_ENDPOINT_0_TX_LENGTH_REG, 0);
    usb_register8(USB_ENDPOINT_0_CONTROL_REG) = UEP_T_RES_NAK | UEP_R_RES_ACK;
    usb_register8(USB_ENDPOINT_1_CONTROL_REG) = 0;
    usb_register8(USB_ENDPOINT_2_CONTROL_REG) = 0;

    bot_reset();

}

static void usb_poll(void) {

    uint16_t status = usb_register16(USB_INTERRUPT_FLAGS_REG);

    if ( status & USB_IRQ_TRANSFER ) {

        unsigned token = (status >> 8) & USB_TOKEN_MASK;
        unsigned endpoint = (status >> 8) & USB_ENDPOINT_MASK;

        if ( token == USB_TOKEN_SETUP ) {

            setup_request();

        } else if ( token == USB_TOKEN_IN && endpoint == 0 ) {

            if ( pending_address ) {

                usb_register8(USB_ADDRESS_REG) = pending_address;
                
                pending_address = 0;

            }

            usb_register8(USB_ENDPOINT_0_CONTROL_REG) = UEP_T_RES_NAK | UEP_R_RES_ACK;

        } else if ( token == USB_TOKEN_OUT && endpoint == USB_OUT_ENDPOINT ) {

            if ( status & (RB_UIS_TOG_OK << 8)) {

                bulk_out(usb_register8(USB_RX_LENGTH_REG));

            }

        } else if ( token == USB_TOKEN_IN && endpoint == USB_IN_ENDPOINT ) {

            bulk_in();

        }

        usb_register8(USB_INTERRUPT_FLAGS_REG) = USB_IRQ_TRANSFER;

    } else if ( status & USB_IRQ_BUS_RESET ) {

        usb_reset();
        usb_register8(USB_INTERRUPT_FLAGS_REG) = USB_IRQ_BUS_RESET;

    } else if ( status & (USB_IRQ_FIFO_OVERFLOW | USB_IRQ_HOST_SOF | USB_IRQ_SUSPEND) ) {

        usb_register8(USB_INTERRUPT_FLAGS_REG) = status;

    }

}

static void start_usb(void) {

    RCC->APB2PCENR |= RCC_APB2Periph_AFIO | RCC_APB2Periph_GPIOA;
    RCC->AHBPCENR |= RCC_USBFS | RCC_AHBPeriph_DMA1;
    RCC->CFGR0 &= ~RCC_USBPRE;

    EXTEN->EXTEN_CTR |= EXTEN_USBFS_IO_EN;

    usb_detach();

    usb_register8(USB_CONTROL_REG) = 0;
    usb_register8(USB_ENDPOINT_4_1_MODE_REG) = RB_UEP1_RX_EN;
    usb_register8(USB_ENDPOINT_2_3_MODE_REG) = RB_UEP2_TX_EN;
    usb_store16(USB_ENDPOINT_0_DMA_REG, (uintptr_t)ep0);
    usb_store16(USB_INTERRUPT_ENABLE_REG, USB_IRQ_TRANSFER | USB_IRQ_BUS_RESET);
    usb_register8(USB_INTERRUPT_FLAGS_REG) = 0xff;

    usb_reset();

    usb_register8(USB_CONTROL_REG) = RB_UC_INT_BUSY | RB_UC_DMA_EN | RB_UC_DEV_PU_EN;
    usb_register8(USB_PORT_CONTROL_REG) = RB_UD_PORT_EN;

}

// Keep branch layout compact enough for the fixed 2 KiB boot region.
__attribute__((naked, noreturn, optimize("no-guess-branch-probability"))) int main(void) {

    usb_base = USB_FS_BASE;

    clock_init();
    start_usb();

    for (;;) {
        usb_poll();
        // Keep servicing filesystem metadata writes after the final UF2 block.
        if ( expected_blocks < -1 && ++expected_blocks == -1 ) {
            usb_detach();
            PFIC->CFGR = 0xbeef0080;
            for (;;) {}
        }
    }

}

#endif
