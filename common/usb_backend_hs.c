#include "common.h"

#if CH32UF2_USB_BACKEND_HS

#include "usb_device.h"
#include "usb_endpoint.h"
#include "ch32fun.h"
#include <string.h>

static uint8_t ep0_buffer[64] __attribute__((aligned(4)));

#define CH32UF2_EP_TX_LEN(ep) (*(volatile uint16_t*)((uintptr_t)&USBHSD->UEP0_TX_LEN + (ep) * 4))
#define CH32UF2_EP_TX_CTRL(ep) (*(volatile uint8_t*)((uintptr_t)&USBHSD->UEP0_TX_CTRL + (ep) * 4))
#define CH32UF2_EP_RX_CTRL(ep) (*(volatile uint8_t*)((uintptr_t)&USBHSD->UEP0_RX_CTRL + (ep) * 4))
#define CH32UF2_EP_RX_MAX(ep) (*(volatile uint16_t*)((uintptr_t)&USBHSD->UEP0_MAX_LEN + (ep) * 4))
#define CH32UF2_EP_RX_DMA(ep) (*(volatile uint32_t*)((uintptr_t)&USBHSD->UEP1_RX_DMA + ((ep) - 1) * 4))
#define CH32UF2_EP_TX_DMA(ep) (*(volatile uint32_t*)((uintptr_t)&USBHSD->UEP1_TX_DMA + ((ep) - 1) * 4))

enum {
    DATA1 = 1 << 3,
    AUTO_TOGGLE = 1 << 5,
};

#if CH32UF2_USB_HS_HSI_CALIBRATION
    #include "usb_hsi_calibration.h"
#endif

static inline void tx_response(unsigned endpoint, uint8_t response) {

    CH32UF2_EP_TX_CTRL(endpoint) = (CH32UF2_EP_TX_CTRL(endpoint) & ~EP_RESPONSE_MASK) | response;

}

static inline void rx_response(unsigned endpoint, uint8_t response) {

    CH32UF2_EP_RX_CTRL(endpoint) = (CH32UF2_EP_RX_CTRL(endpoint) & ~EP_RESPONSE_MASK) | response;

}

void ch32uf2_usb_hw_set_address(uint8_t address) {

    USBHSD->DEV_AD = address;

}

void ch32uf2_usb_hw_ep0_in(const void* data, uint16_t length) {

    if ( length ) {

        memcpy(ep0_buffer, data, length);

    }

    CH32UF2_EP_TX_LEN(0) = length;

    tx_response(0, EP_ACK);

}

void ch32uf2_usb_hw_ep0_out(void) {

    rx_response(0, EP_ACK);

}

void ch32uf2_usb_hw_ep0_stall(void) {

    CH32UF2_EP_TX_LEN(0) = 0;

    tx_response(0, EP_STALL);
    rx_response(0, EP_STALL);

}

void ch32uf2_usb_hw_bulk_in(const void* data, uint16_t length) {

    CH32UF2_EP_TX_DMA(2) = (uintptr_t)data;
    CH32UF2_EP_TX_LEN(2) = length;

    tx_response(2, EP_ACK);

}

void ch32uf2_usb_hw_bulk_out(void* data, uint16_t length) {

    CH32UF2_EP_RX_DMA(1) = (uintptr_t)data;
    CH32UF2_EP_RX_MAX(1) = length;

    #if CH32UF2_USB_HS_HSI_CALIBRATION

        if ( ch32uf2_usb_hsi_hold_bulk_out() ) {
            return;
        }

    #endif

    rx_response(1, EP_ACK);

}

void ch32uf2_usb_hw_bulk_reset(void) {

    #if CH32UF2_USB_HS_HSI_CALIBRATION
        ch32uf2_usb_hsi_bulk_reset();
    #endif

    USBHSD->ENDP_CONFIG = 1 | (1UL << 16) | (1UL << 17) | (1UL << 2);
    CH32UF2_EP_TX_LEN(1) = CH32UF2_EP_TX_LEN(2) = 0;
    CH32UF2_EP_RX_MAX(1) = CH32UF2_BULK_SIZE;
    CH32UF2_EP_TX_CTRL(1) = AUTO_TOGGLE | EP_NAK;
    CH32UF2_EP_RX_CTRL(1) = AUTO_TOGGLE | EP_NAK;
    CH32UF2_EP_TX_CTRL(2) = AUTO_TOGGLE | EP_NAK;
    CH32UF2_EP_RX_CTRL(2) = AUTO_TOGGLE | EP_NAK;

}

static void service_usb(void) {

    const uint8_t flags = USBHSD->INT_FG;

    if ( flags & USB_IRQ_BUS_RESET ) {

        #if CH32UF2_USB_HS_HSI_CALIBRATION
            ch32uf2_usb_hsi_bus_reset();
        #endif

        USBHSD->DEV_AD = 0;
        CH32UF2_EP_TX_CTRL(0) = EP_NAK;
        CH32UF2_EP_RX_CTRL(0) = EP_ACK;

        ch32uf2_usb_bus_reset();

        USBHSD->INT_FG = flags & (USB_IRQ_SETUP | USB_IRQ_TRANSFER | USB_IRQ_BUS_RESET);

    } else if ( flags & USB_IRQ_TRANSFER ) {

        const uint8_t status = USBHSD->INT_ST;
        const uint8_t token = status & USB_TOKEN_MASK;
        const uint8_t endpoint = status & USB_ENDPOINT_MASK;

        if ( token == USB_TOKEN_OUT && (status & USB_TOKEN_TOGGLE_OK)) {

            if ( endpoint == 1 ) {

                rx_response(1, EP_NAK);

                USBHSD->INT_FG = USB_IRQ_TRANSFER;

                ch32uf2_usb_bulk_out_complete(USBHSD->RX_LEN);

                return;

            }

        } else if ( token == USB_TOKEN_IN ) {

            if ( endpoint == 0 ) {

                ch32uf2_usb_ep0_in_complete();

            } else if ( endpoint == 2 ) {

                tx_response(2, EP_NAK);

                USBHSD->INT_FG = USB_IRQ_TRANSFER;

                ch32uf2_usb_bulk_in_complete();

                return;

            }

        }

        USBHSD->INT_FG = USB_IRQ_TRANSFER;

    } else if ( flags & USB_IRQ_SETUP ) {

        CH32UF2_EP_RX_CTRL(0) = EP_NAK | DATA1;
        CH32UF2_EP_TX_CTRL(0) = EP_NAK | DATA1;

        ch32uf2_usb_setup_received((const CH32UF2Setup*)ep0_buffer);

        USBHSD->INT_FG = USB_IRQ_SETUP;

    } else if ( flags ) {

        USBHSD->INT_FG = flags;

    }

}

static void attach_usb(void) {

    USBHSD->HOST_CTRL = USBHS_UH_PHY_SUSPENDM;
    USBHSD->CONTROL = USBHS_UC_SPEED_HIGH | USBHS_UC_INT_BUSY | USBHS_UC_DMA_EN;
    USBHSD->INT_EN = USB_IRQ_SETUP | USB_IRQ_SUSPEND | USB_IRQ_TRANSFER | USB_IRQ_BUS_RESET;
    USBHSD->ENDP_CONFIG = 1 | (1UL << 16);
    USBHSD->ENDP_TYPE = 0;
    USBHSD->BUF_MODE = 0;
    USBHSD->UEP0_DMA = (uintptr_t)ep0_buffer;
    USBHSD->UEP0_MAX_LEN = 64;
    CH32UF2_EP_TX_LEN(0) = 0;
    CH32UF2_EP_TX_CTRL(0) = EP_NAK;
    CH32UF2_EP_RX_CTRL(0) = EP_ACK;
    USBHSD->DEV_AD = 0;
    USBHSD->INT_FG = 0xff;

    ch32uf2_usb_bus_reset();

    USBHSD->CONTROL |= USBHS_UC_DEV_PU_EN;

    NVIC_ClearPendingIRQ(USBHS_IRQn);
    
    NVIC_EnableIRQ(USBHS_IRQn);

}

#if CH32UF2_USB_HS_HSI_CALIBRATION

    bool ch32uf2_usb_hsi_high_speed(void) {
        return (USBHSD->SPEED_TYPE & USBHS_USB_SPEED_TYPE) == USBHS_USB_SPEED_HIGH;
    }

    uint16_t ch32uf2_usb_hsi_frame(void) {

        const uint16_t frame = USBHSD->FRAME_NO;
        return ch32uf2_usb_hsi_high_speed() ? frame : frame & 0x7ff;

    }

    void ch32uf2_usb_hsi_detach(void) {

        NVIC_DisableIRQ(USBHS_IRQn);

        USBHSD->CONTROL = USBHS_UC_RESET_SIE | USBHS_UC_CLR_ALL;
        RCC->CFGR2 &= ~RCC_USBHSPLL;

    }

    void ch32uf2_usb_hsi_attach(void) {

        RCC->CFGR2 |= RCC_USBHSPLL;

        attach_usb();

    }

    void ch32uf2_usb_hsi_ack_bulk_out(void) {

        rx_response(1, EP_ACK);

    }

#endif

void ch32uf2_usb_hw_init(void) {

    #if CH32UF2_USB_HS_HSI_CALIBRATION

        SysTick->CTLR = 0;
        SysTick->CNT = 0;
        SysTick->SR = 0;
        SysTick->CTLR = SYSTICK_CTLR_STCLK | SYSTICK_CTLR_STE;

        ch32uf2_usb_hsi_begin();

    #endif

    attach_usb();

}

__attribute__((interrupt, used, externally_visible)) void USBHS_IRQHandler(void) {
    service_usb();
}

#endif
