#include "common.h"

#if CH32UF2_USB_BACKEND_FS

#include "usb_device.h"
#include "usb_endpoint.h"
#include "ch32fun.h"
#include <string.h>

static uint8_t ep0_buffer[64] __attribute__((aligned(4)));

#if CH32UF2_CH5XX_LOADER

    typedef struct {
        volatile uint8_t BASE_CTRL, UDEV_CTRL, INT_EN, DEV_ADDR;
        volatile uint8_t reserved0, MIS_ST, INT_FG, INT_ST, RX_LEN;
        volatile uint8_t reserved1[3];
        volatile uint8_t UEP4_1_MOD, UEP2_3_MOD, UEP567_MOD, reserved2;

        #if CH32UF2_CH584_585
            volatile uint32_t EP_DMA[4];
        #else
            struct {
                volatile uint16_t DMA, reserved;
            } EP_DMA[4];
        #endif

        struct {
            volatile uint8_t TX_LEN, reserved0, CTRL, reserved1;
        } EP_CTRL[5];
        
    } CH57USB;

    #define CH32UF2_USBFS_REGISTERS ((CH57USB*)0x40008000UL)
    #if CH32UF2_CH584_585
        #define CH32UF2_DMA_VALUE(pointer) ((uintptr_t)(pointer) & 0x1ffff)
        #define CH32UF2_EP_DMA(endpoint) CH32UF2_USBFS_REGISTERS->EP_DMA[endpoint]
    #else
        #define CH32UF2_DMA_VALUE(pointer) ((uintptr_t)(pointer) & 0xffff)
        #define CH32UF2_EP_DMA(endpoint) CH32UF2_USBFS_REGISTERS->EP_DMA[endpoint].DMA
    #endif
    #define CH32UF2_EP0_DMA CH32UF2_EP_DMA(0)
    #define CH32UF2_EP1_DMA CH32UF2_EP_DMA(1)
    #define CH32UF2_EP2_DMA CH32UF2_EP_DMA(2)
    #define CH32UF2_EP0_LEN CH32UF2_USBFS_REGISTERS->EP_CTRL[0].TX_LEN
    #define CH32UF2_EP1_LEN CH32UF2_USBFS_REGISTERS->EP_CTRL[1].TX_LEN
    #define CH32UF2_EP2_LEN CH32UF2_USBFS_REGISTERS->EP_CTRL[2].TX_LEN
    #define CH32UF2_EP0_CTRL CH32UF2_USBFS_REGISTERS->EP_CTRL[0].CTRL
    #define CH32UF2_EP1_CTRL CH32UF2_USBFS_REGISTERS->EP_CTRL[1].CTRL
    #define CH32UF2_EP2_CTRL CH32UF2_USBFS_REGISTERS->EP_CTRL[2].CTRL
    #define CH32UF2_COMBINED_CTRL 1
    #define CH32UF2_USB_IRQ USB_IRQn

#else

    #if defined(CH32H41x)
        #define CH32UF2_USBFS_REGISTERS USBFSD
    #else
        #define CH32UF2_USBFS_REGISTERS USBOTG_FS
    #endif

    #define CH32UF2_DMA_VALUE(pointer) ((uintptr_t)(pointer))
    #define CH32UF2_EP0_DMA CH32UF2_USBFS_REGISTERS->UEP0_DMA
    #define CH32UF2_EP1_DMA CH32UF2_USBFS_REGISTERS->UEP1_DMA
    #define CH32UF2_EP2_DMA CH32UF2_USBFS_REGISTERS->UEP2_DMA
    #define CH32UF2_EP0_LEN CH32UF2_USBFS_REGISTERS->UEP0_TX_LEN
    #define CH32UF2_EP1_LEN CH32UF2_USBFS_REGISTERS->UEP1_TX_LEN
    #define CH32UF2_EP2_LEN CH32UF2_USBFS_REGISTERS->UEP2_TX_LEN
    #define CH32UF2_EP0_TX_CTRL CH32UF2_USBFS_REGISTERS->UEP0_TX_CTRL
    #define CH32UF2_EP0_RX_CTRL CH32UF2_USBFS_REGISTERS->UEP0_RX_CTRL
    #define CH32UF2_EP1_TX_CTRL CH32UF2_USBFS_REGISTERS->UEP1_TX_CTRL
    #define CH32UF2_EP1_RX_CTRL CH32UF2_USBFS_REGISTERS->UEP1_RX_CTRL
    #define CH32UF2_EP2_TX_CTRL CH32UF2_USBFS_REGISTERS->UEP2_TX_CTRL
    #define CH32UF2_EP2_RX_CTRL CH32UF2_USBFS_REGISTERS->UEP2_RX_CTRL

    #if defined(CH32H41x)
        #define CH32UF2_USB_IRQ USBFS_IRQn
    #elif defined(CH32V30x)
        #define CH32UF2_USB_IRQ OTG_FS_IRQn
    #else
        #define CH32UF2_USB_IRQ USBHD_IRQn
    #endif

#endif

#if CH32UF2_COMBINED_CTRL

    enum {
        RX_RESPONSE_SHIFT = 2,
        TX_DATA1 = 1 << 6,
        RX_DATA1 = 1 << 7,
        AUTO_TOGGLE = 1 << 4,
    };

#else

    enum {
        RX_RESPONSE_SHIFT = 0,
        TX_DATA1 = 1 << 2,
        RX_DATA1 = 1 << 2,
        AUTO_TOGGLE = 1 << 3,
    };

#endif

static inline void tx_response(volatile uint8_t* control, uint8_t response) {

    *control = (*control & ~EP_RESPONSE_MASK) | response;

}

static inline void rx_response(volatile uint8_t* control, uint8_t response) {

    *control = (*control & ~(EP_RESPONSE_MASK << RX_RESPONSE_SHIFT)) | (response << RX_RESPONSE_SHIFT);

}

void ch32uf2_usb_hw_set_address(uint8_t address) {

    CH32UF2_USBFS_REGISTERS->DEV_ADDR = address;

}

void ch32uf2_usb_hw_ep0_in(const void* data, uint16_t length) {

    if ( length ) {

        memcpy(ep0_buffer, data, length);

    }

    CH32UF2_EP0_LEN = length;

    #if CH32UF2_COMBINED_CTRL
        tx_response(&CH32UF2_EP0_CTRL, EP_ACK);
    #else
        tx_response(&CH32UF2_EP0_TX_CTRL, EP_ACK);
    #endif

}

void ch32uf2_usb_hw_ep0_out(void) {

    #if CH32UF2_COMBINED_CTRL
        rx_response(&CH32UF2_EP0_CTRL, EP_ACK);
    #else
        rx_response(&CH32UF2_EP0_RX_CTRL, EP_ACK);
    #endif

}

void ch32uf2_usb_hw_ep0_stall(void) {

    CH32UF2_EP0_LEN = 0;

    #if CH32UF2_COMBINED_CTRL
        CH32UF2_EP0_CTRL = EP_STALL | (EP_STALL << RX_RESPONSE_SHIFT);
    #else

        tx_response(&CH32UF2_EP0_TX_CTRL, EP_STALL);
        rx_response(&CH32UF2_EP0_RX_CTRL, EP_STALL);

    #endif

}

void ch32uf2_usb_hw_bulk_in(const void* data, uint16_t length) {

    CH32UF2_EP2_DMA = CH32UF2_DMA_VALUE(data);
    CH32UF2_EP2_LEN = length;

    #if CH32UF2_COMBINED_CTRL
        tx_response(&CH32UF2_EP2_CTRL, EP_ACK);
    #else
        tx_response(&CH32UF2_EP2_TX_CTRL, EP_ACK);
    #endif

}

void ch32uf2_usb_hw_bulk_out(void* data, uint16_t length) {

    (void)length;
    CH32UF2_EP1_DMA = CH32UF2_DMA_VALUE(data);

    #if CH32UF2_COMBINED_CTRL
        rx_response(&CH32UF2_EP1_CTRL, EP_ACK);
    #else
        rx_response(&CH32UF2_EP1_RX_CTRL, EP_ACK);
    #endif

}

void ch32uf2_usb_hw_bulk_reset(void) {

    CH32UF2_EP1_LEN = CH32UF2_EP2_LEN = 0;

    #if CH32UF2_COMBINED_CTRL

        CH32UF2_EP1_CTRL = AUTO_TOGGLE | (EP_ACK << RX_RESPONSE_SHIFT) | EP_NAK;
        CH32UF2_EP2_CTRL = AUTO_TOGGLE | (EP_NAK << RX_RESPONSE_SHIFT) | EP_NAK;

    #else

        CH32UF2_EP1_TX_CTRL = AUTO_TOGGLE | EP_NAK;
        CH32UF2_EP1_RX_CTRL = AUTO_TOGGLE | (EP_ACK << RX_RESPONSE_SHIFT);
        CH32UF2_EP2_TX_CTRL = AUTO_TOGGLE | EP_NAK;
        CH32UF2_EP2_RX_CTRL = AUTO_TOGGLE | (EP_NAK << RX_RESPONSE_SHIFT);

    #endif

}

static void service_usb(void) {

    uint8_t flags = CH32UF2_USBFS_REGISTERS->INT_FG;

    if ( flags & USB_IRQ_TRANSFER ) {

        const uint8_t status = CH32UF2_USBFS_REGISTERS->INT_ST;
        const uint8_t token = status & USB_TOKEN_MASK;
        const uint8_t endpoint = status & USB_ENDPOINT_MASK;

        #if CH32UF2_CH584_585
            // The token reaches idle after any earlier IN or OUT completes.
            // SETUP_ACT then reports EP0 SETUP while the endpoint field is stale.
            const bool setup = token == USB_TOKEN_SETUP && (status & RB_UIS_SETUP_ACT);
        #elif defined(CH32H417)
            // SETUP reports EP0, but the endpoint field can retain the previous
            // endpoint (including a NAKed CDC notification IN).
            const bool setup = token == USB_TOKEN_SETUP;
        #else
            const bool setup = token == USB_TOKEN_SETUP && endpoint == 0;
        #endif

        if ( setup ) {

            #if CH32UF2_COMBINED_CTRL

                CH32UF2_EP0_CTRL = TX_DATA1 | EP_NAK | RX_DATA1 | (EP_NAK << RX_RESPONSE_SHIFT);

            #else

                CH32UF2_EP0_TX_CTRL = TX_DATA1 | EP_NAK;
                CH32UF2_EP0_RX_CTRL = RX_DATA1 | (EP_NAK << RX_RESPONSE_SHIFT);

            #endif

            ch32uf2_usb_setup_received((const CH32UF2Setup*)ep0_buffer);

        } else if ( token == USB_TOKEN_IN ) {

            if ( endpoint == 0 ) {

                #if CH32UF2_COMBINED_CTRL
                    CH32UF2_EP0_CTRL ^= TX_DATA1;
                #else
                    CH32UF2_EP0_TX_CTRL ^= TX_DATA1;
                #endif

                ch32uf2_usb_ep0_in_complete();

            } else if ( endpoint == 2 ) {

                #if CH32UF2_COMBINED_CTRL
                    tx_response(&CH32UF2_EP2_CTRL, EP_NAK);
                #else
                    tx_response(&CH32UF2_EP2_TX_CTRL, EP_NAK);
                #endif

                ch32uf2_usb_bulk_in_complete();

            }

        } else if ( token == USB_TOKEN_OUT && endpoint == 1 ) {

            #if CH32UF2_COMBINED_CTRL
                rx_response(&CH32UF2_EP1_CTRL, EP_NAK);
            #else
                rx_response(&CH32UF2_EP1_RX_CTRL, EP_NAK);
            #endif

            ch32uf2_usb_bulk_out_complete(CH32UF2_USBFS_REGISTERS->RX_LEN);

        }

        CH32UF2_USBFS_REGISTERS->INT_FG = USB_IRQ_TRANSFER;

    } else if ( flags & USB_IRQ_BUS_RESET ) {

        ch32uf2_usb_bus_reset();

        CH32UF2_USBFS_REGISTERS->INT_FG = USB_IRQ_BUS_RESET;

    } else if ( flags ) {

        CH32UF2_USBFS_REGISTERS->INT_FG = flags;

    }

}

void ch32uf2_usb_hw_init(void) {

    CH32UF2_USBFS_REGISTERS->BASE_CTRL = USB_FS_RESET_ENGINE | USB_FS_CLEAR_FIFO;

    for (volatile unsigned wait = 0; wait < 200; ++wait) {
        __asm__ volatile ("nop");
    }

    CH32UF2_USBFS_REGISTERS->BASE_CTRL = 0;
    CH32UF2_EP0_DMA = CH32UF2_DMA_VALUE(ep0_buffer);
    CH32UF2_USBFS_REGISTERS->UEP4_1_MOD = USB_FS_ENDPOINT_1_RX_ENABLE;
    CH32UF2_USBFS_REGISTERS->UEP2_3_MOD = USB_FS_ENDPOINT_2_TX_ENABLE;
    CH32UF2_USBFS_REGISTERS->INT_EN = USB_IRQ_TRANSFER | USB_IRQ_BUS_RESET;
    CH32UF2_USBFS_REGISTERS->INT_FG = 0xff;

    ch32uf2_usb_bus_reset();

    NVIC_ClearPendingIRQ(CH32UF2_USB_IRQ);

    CH32UF2_USBFS_REGISTERS->BASE_CTRL = USB_FS_DEVICE_PULLUP_ENABLE | USB_FS_NAK_WHILE_BUSY | USB_FS_DMA_ENABLE;
    #if CH32UF2_CH584_585
        CH32UF2_USBFS_REGISTERS->UDEV_CTRL = USB_FS_PORT_ENABLE;
    #else
        CH32UF2_USBFS_REGISTERS->UDEV_CTRL = USB_FS_PORT_PULLDOWN_DISABLE | USB_FS_PORT_ENABLE;
    #endif

    NVIC_EnableIRQ(CH32UF2_USB_IRQ);

}

__attribute__((interrupt, used, externally_visible)) void USBFS_IRQHandler(void) {
    service_usb();
}

#endif
