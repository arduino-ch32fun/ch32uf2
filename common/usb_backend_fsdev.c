#include "common.h"

#if CH32UF2_USB_BACKEND_FSDEV

#include "usb_device.h"
#include "ch32fun.h"

#define CH32UF2_PMA_BASE 0x80
#define CH32UF2_EP0_TX_PMA (CH32UF2_PMA_BASE + 0 * 64)
#define CH32UF2_EP0_RX_PMA (CH32UF2_PMA_BASE + 1 * 64)
#define CH32UF2_EP1_RX_PMA (CH32UF2_PMA_BASE + 2 * 64)
#define CH32UF2_EP2_TX_PMA (CH32UF2_PMA_BASE + 3 * 64)

#define CH32UF2_EPR_CTR_RX 0x8000
#define CH32UF2_EPR_STAT_RX_MASK 0x3000
#define CH32UF2_EPR_STAT_RX_DIS 0x0000
#define CH32UF2_EPR_STAT_RX_STALL 0x1000
#define CH32UF2_EPR_STAT_RX_NAK 0x2000
#define CH32UF2_EPR_STAT_RX_ACK 0x3000
#define CH32UF2_EPR_SETUP 0x0800
#define CH32UF2_EPR_TYPE_MASK 0x0600
#define CH32UF2_EPR_TYPE_BULK 0x0000
#define CH32UF2_EPR_TYPE_CONTROL 0x0200
#define CH32UF2_EPR_KIND 0x0100
#define CH32UF2_EPR_CTR_TX 0x0080
#define CH32UF2_EPR_STAT_TX_MASK 0x0030
#define CH32UF2_EPR_STAT_TX_DIS 0x0000
#define CH32UF2_EPR_STAT_TX_STALL 0x0010
#define CH32UF2_EPR_STAT_TX_NAK 0x0020
#define CH32UF2_EPR_STAT_TX_ACK 0x0030
#define CH32UF2_EPR_ADDRESS 0x000f

static CH32UF2Setup setup_buffer;
static void* bulk_out_buffer;

static inline volatile USBD_BTABLE_TypeDef*table(unsigned endpoint) {

    return &((volatile USBD_BTABLE_TypeDef*)CAN_USBD_SHARED_BASE)[endpoint];

}

static inline volatile uint32_t*pma(uint16_t address) {

    return (volatile uint32_t*)(CAN_USBD_SHARED_BASE + (uint32_t)address * 2);

}

static void pma_write(uint16_t address, const void* source, uint16_t length) {

    const uint8_t* bytes = source;
    volatile uint32_t* destination = pma(address);

    for (uint16_t i = 0; i < length; i += 2) {

        uint16_t value = bytes[i];

        if ( i + 1 < length ) {

            value |= (uint16_t)bytes[i + 1] << 8;

        }

        *destination++ = value;

    }

}

static void pma_read(void* destination, uint16_t address, uint16_t length) {

    uint8_t* bytes = destination;
    volatile uint32_t* source = pma(address);

    for (uint16_t i = 0; i < length; i += 2) {

        const uint16_t value = *source++;
        bytes[i] = value;

        if ( i + 1 < length ) {

            bytes[i + 1] = value >> 8;

        }

    }

}

static void set_status(unsigned endpoint, uint16_t mask, uint16_t value) {

    const uint16_t current = USBD->EPR[endpoint];
    uint16_t write = current & (CH32UF2_EPR_ADDRESS | CH32UF2_EPR_TYPE_MASK | CH32UF2_EPR_KIND);
    
    write |= (current & mask) ^ value;
    write |= CH32UF2_EPR_CTR_RX | CH32UF2_EPR_CTR_TX;

    USBD->EPR[endpoint] = write;

}

static void configure_endpoints(void) {

    for (unsigned endpoint = 0; endpoint < 8; ++endpoint) {
        USBD->EPR[endpoint] = endpoint;
    }

    USBD->EPR[0] = CH32UF2_EPR_TYPE_CONTROL | 0;
    USBD->EPR[1] = CH32UF2_EPR_TYPE_BULK | 1;
    USBD->EPR[2] = CH32UF2_EPR_TYPE_BULK | 2;

    set_status(0, CH32UF2_EPR_STAT_RX_MASK, CH32UF2_EPR_STAT_RX_ACK);
    set_status(0, CH32UF2_EPR_STAT_TX_MASK, CH32UF2_EPR_STAT_TX_NAK);
    set_status(1, CH32UF2_EPR_STAT_RX_MASK, CH32UF2_EPR_STAT_RX_ACK);
    set_status(1, CH32UF2_EPR_STAT_TX_MASK, CH32UF2_EPR_STAT_TX_DIS);
    set_status(2, CH32UF2_EPR_STAT_RX_MASK, CH32UF2_EPR_STAT_RX_DIS);
    set_status(2, CH32UF2_EPR_STAT_TX_MASK, CH32UF2_EPR_STAT_TX_NAK);

}

void ch32uf2_usb_hw_set_address(uint8_t address) {

    USBD->DADDR = USBD_EF | address;

}

void ch32uf2_usb_hw_ep0_in(const void* data, uint16_t length) {

    pma_write(CH32UF2_EP0_TX_PMA, data, length);

    table(0)->COUNTn_TX = length;

    set_status(0, CH32UF2_EPR_STAT_TX_MASK, CH32UF2_EPR_STAT_TX_ACK);

}

void ch32uf2_usb_hw_ep0_out(void) {

    set_status(0, CH32UF2_EPR_STAT_RX_MASK, CH32UF2_EPR_STAT_RX_ACK);

}

void ch32uf2_usb_hw_ep0_stall(void) {

    table(0)->COUNTn_TX = 0;

    set_status(0, CH32UF2_EPR_STAT_TX_MASK, CH32UF2_EPR_STAT_TX_STALL);
    set_status(0, CH32UF2_EPR_STAT_RX_MASK, CH32UF2_EPR_STAT_RX_STALL);

}

void ch32uf2_usb_hw_bulk_in(const void* data, uint16_t length) {

    pma_write(CH32UF2_EP2_TX_PMA, data, length);

    table(2)->COUNTn_TX = length;

    set_status(2, CH32UF2_EPR_STAT_TX_MASK, CH32UF2_EPR_STAT_TX_ACK);

}

void ch32uf2_usb_hw_bulk_out(void* data, uint16_t length) {

    (void)length;

    bulk_out_buffer = data;

    set_status(1, CH32UF2_EPR_STAT_RX_MASK, CH32UF2_EPR_STAT_RX_ACK);

}

void ch32uf2_usb_hw_bulk_reset(void) {

    table(2)->COUNTn_TX = 0;

    set_status(1, CH32UF2_EPR_STAT_RX_MASK, CH32UF2_EPR_STAT_RX_ACK);
    set_status(2, CH32UF2_EPR_STAT_TX_MASK, CH32UF2_EPR_STAT_TX_NAK);

}

static void clear_rx(unsigned endpoint) {

    const uint16_t reg = USBD->EPR[endpoint];
    USBD->EPR[endpoint] = (reg & (CH32UF2_EPR_ADDRESS | CH32UF2_EPR_TYPE_MASK | CH32UF2_EPR_KIND)) | CH32UF2_EPR_CTR_TX;

}

static void clear_tx(unsigned endpoint) {

    const uint16_t reg = USBD->EPR[endpoint];
    USBD->EPR[endpoint] = (reg & (CH32UF2_EPR_ADDRESS | CH32UF2_EPR_TYPE_MASK | CH32UF2_EPR_KIND)) | CH32UF2_EPR_CTR_RX;

}

static void service_usb(void) {

    uint16_t interrupt = USBD->ISTR;

    if ( interrupt & USBD_RESET ) {

        USBD->ISTR = ~USBD_RESET;

        configure_endpoints();

        ch32uf2_usb_bus_reset();

        USBD->DADDR = USBD_EF;

        return;

    }

    while ( USBD->ISTR & USBD_CTR ) {

        const unsigned endpoint = USBD->ISTR & USBD_EP_ID;
        const uint16_t endpoint_status = USBD->EPR[endpoint];

        if ( endpoint_status & CH32UF2_EPR_CTR_RX ) {

            const uint16_t length = table(endpoint)->COUNTn_RX & 0x03ff;

            if ( endpoint == 0 && (endpoint_status & CH32UF2_EPR_SETUP)) {

                pma_read(&setup_buffer, CH32UF2_EP0_RX_PMA, sizeof(setup_buffer));
                
                clear_rx(0);
                
                set_status(0, CH32UF2_EPR_STAT_RX_MASK, CH32UF2_EPR_STAT_RX_NAK);
                
                ch32uf2_usb_setup_received(&setup_buffer);

            } else if ( endpoint == 1 ) {

                pma_read(bulk_out_buffer, CH32UF2_EP1_RX_PMA, length);
                
                clear_rx(1);
                
                set_status(1, CH32UF2_EPR_STAT_RX_MASK, CH32UF2_EPR_STAT_RX_NAK);
                
                ch32uf2_usb_bulk_out_complete(length);

            } else {

                clear_rx(endpoint);

            }

        } else if ( endpoint_status & CH32UF2_EPR_CTR_TX ) {

            clear_tx(endpoint);

            if ( endpoint == 0 ) {

                ch32uf2_usb_ep0_in_complete();

            } else if ( endpoint == 2 ) {

                set_status(2, CH32UF2_EPR_STAT_TX_MASK, CH32UF2_EPR_STAT_TX_NAK);
                
                ch32uf2_usb_bulk_in_complete();

            }

        }
    }

    interrupt = USBD->ISTR;

    if ( interrupt & (USBD_ERR | USBD_PMAOVR | USBD_ESOF | USBD_SOF | USBD_WKUP | USBD_SUSP)) {

        USBD->ISTR = ~(USBD_ERR | USBD_PMAOVR | USBD_ESOF | USBD_SOF | USBD_WKUP | USBD_SUSP);

    }

}

void ch32uf2_usb_hw_init(void) {

    USBD->CNTR = USBD_FRES | USBD_PDWN;

    for (volatile unsigned wait = 0; wait < 200; ++wait) {
        __asm__ volatile ("nop");
    }

    USBD->CNTR = 0;
    USBD->ISTR = 0;
    USBD->BTABLE = 0;
    table(0)->ADDn_TX = CH32UF2_EP0_TX_PMA;
    table(0)->ADDn_RX = CH32UF2_EP0_RX_PMA;
    table(0)->COUNTn_RX = 0x8400;
    table(1)->ADDn_RX = CH32UF2_EP1_RX_PMA;
    table(1)->COUNTn_RX = 0x8400;
    table(2)->ADDn_TX = CH32UF2_EP2_TX_PMA;
    table(2)->COUNTn_TX = 0;

    configure_endpoints();

    NVIC_ClearPendingIRQ(USB_LP_CAN1_RX0_IRQn);
    
    USBD->DADDR = USBD_EF;
    USBD->CNTR = USBD_CTRM | USBD_RESETM | USBD_PMAOVRM | USBD_ERRM;
    EXTEN->EXTEN_CTR |= EXTEN_USBD_PU_EN;

    NVIC_EnableIRQ(USB_LP_CAN1_RX0_IRQn);

}

__attribute__((interrupt, used, externally_visible)) void USB_LP_CAN1_RX0_IRQHandler(void) {
    service_usb();
}

#endif
