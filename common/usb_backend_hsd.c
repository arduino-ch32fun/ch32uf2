#include "common.h"

#if defined(CH32UF2_USB_HSD_REGISTERS)

#include "usb_hardware.h"
#include "usb_device.h"
#include <string.h>

#if CH32UF2_USB_HS_HSI_CALIBRATION
    #include "usb_hsi_calibration.h"
#endif

static USBHSD_TypeDef *const registers = CH32UF2_USB_HSD_REGISTERS;

static uintptr_t dma_address(const void *data) {
    return (uintptr_t)data & CH32UF2_USB_DMA_MASK;
}

static uint8_t control_buffer[CH32UF2_EP0_SIZE] __attribute__((aligned(4)));
static uint8_t control_in_toggle;
static uint8_t bulk_out_toggle;
static uint8_t bulk_in_toggle;

bool ch32uf2_usb_hw_high_speed(void) {

    return (registers->MIS_ST & USBHS_UDMS_HS_MOD) != 0;

}

void ch32uf2_usb_hw_set_address(uint8_t address) {

    registers->DEV_AD = address;

}

void ch32uf2_usb_hw_ep0_in(const void* data, uint16_t length) {

    if ( length ) {
        memcpy(control_buffer, data, length);
    }

    registers->UEP0_TX_LEN = length;
    registers->UEP0_TX_CTRL = control_in_toggle | USBHS_UEP_T_RES_ACK;

}

void ch32uf2_usb_hw_ep0_out(void) {

    // Rearming after status-IN must not clear a newly arrived SETUP.
    // R_DONE is cleared by writing zero when service_control_out consumes it.
    registers->UEP0_RX_CTRL = USBHS_UEP_R_DONE | USBHS_UEP_R_TOG_DATA1 | USBHS_UEP_R_RES_ACK;

}

void ch32uf2_usb_hw_ep0_stall(void) {

    registers->UEP0_TX_CTRL = USBHS_UEP_T_RES_STALL;
    registers->UEP0_RX_CTRL = USBHS_UEP_R_RES_STALL;

}

void ch32uf2_usb_hw_bulk_in(const void* data, uint16_t length) {

    registers->UEP2_TX_DMA = dma_address(data);
    registers->UEP2_TX_LEN = length;
    registers->UEP2_TX_CTRL = bulk_in_toggle | USBHS_UEP_T_RES_ACK;

}

void ch32uf2_usb_hw_bulk_out(void* data, uint16_t length) {

    registers->UEP1_RX_DMA = dma_address(data);
    registers->UEP1_MAX_LEN = length;

    #if CH32UF2_USB_HS_HSI_CALIBRATION

        if ( ch32uf2_usb_hsi_hold_bulk_out() ) {
            return;
        }

    #endif

    registers->UEP1_RX_CTRL = bulk_out_toggle | USBHS_UEP_R_RES_ACK;

}

void ch32uf2_usb_hw_bulk_reset(void) {

    #if CH32UF2_USB_HS_HSI_CALIBRATION
        ch32uf2_usb_hsi_bulk_reset();
    #endif

    bulk_out_toggle = USBHS_UEP_R_TOG_DATA0;
    bulk_in_toggle = USBHS_UEP_T_TOG_DATA0;
    registers->UEP1_RX_CTRL = USBHS_UEP_R_RES_NAK;
    registers->UEP2_TX_CTRL = USBHS_UEP_T_RES_NAK;

}

static void complete_control_in(void) {

    registers->UEP0_TX_CTRL = USBHS_UEP_T_RES_NAK;
    control_in_toggle ^= USBHS_UEP_T_TOG_DATA1;

    ch32uf2_usb_ep0_in_complete();

}

static void service_control_out(uint8_t status) {

    if ( status & USBHS_UEP_R_SETUP_IS ) {

        // SETUP and the preceding status-IN completion can be pending together.
        CH32UF2Setup setup;

        memcpy(&setup, control_buffer, sizeof(setup));

        if ( registers->UEP0_TX_CTRL & USBHS_UEP_T_DONE ) {
            complete_control_in();
        }

        control_in_toggle = USBHS_UEP_T_TOG_DATA1;
        registers->UEP0_TX_CTRL = USBHS_UEP_T_RES_NAK;
        registers->UEP0_RX_CTRL = USBHS_UEP_R_RES_NAK;

        ch32uf2_usb_setup_received(&setup);

    } else if ( status & USBHS_UEP_R_TOG_MATCH ) {

        registers->UEP0_RX_CTRL = USBHS_UEP_R_RES_NAK;

    } else {

        ch32uf2_usb_hw_ep0_out();

    }

}

static void service_usb(void) {

    const uint8_t flags = registers->INT_FG;
    registers->INT_FG = flags & ~USBHS_UDIF_TRANSFER;

    if ( flags & USBHS_UDIF_BUS_RST ) {

        #if CH32UF2_USB_HS_HSI_CALIBRATION
            ch32uf2_usb_hsi_bus_reset();
        #endif

        registers->UEP0_TX_CTRL = USBHS_UEP_T_RES_NAK;

        ch32uf2_usb_bus_reset();

        return;

    }

    if ( !(flags & USBHS_UDIF_TRANSFER) ) {
        return;
    }

    // TRANSFER is the aggregate completion signal. Service each active
    // endpoint, since INT_ST can describe only one pending transaction.
    const uint8_t control_out = registers->UEP0_RX_CTRL;

    if ( control_out & USBHS_UEP_R_DONE ) {
        service_control_out(control_out);
    }

    if ( registers->UEP0_TX_CTRL & USBHS_UEP_T_DONE ) {
        complete_control_in();
    }

    const uint8_t bulk_out = registers->UEP1_RX_CTRL;

    if ( bulk_out & USBHS_UEP_R_DONE ) {

        if ( bulk_out & USBHS_UEP_R_TOG_MATCH ) {

            const uint16_t length = registers->UEP1_RX_LEN;
            registers->UEP1_RX_CTRL = USBHS_UEP_R_RES_NAK;
            bulk_out_toggle ^= USBHS_UEP_R_TOG_DATA1;

            ch32uf2_usb_bulk_out_complete(length);

        } else {

            registers->UEP1_RX_CTRL = bulk_out_toggle | USBHS_UEP_R_RES_ACK;

        }

    }

    if ( registers->UEP2_TX_CTRL & USBHS_UEP_T_DONE ) {

        registers->UEP2_TX_CTRL = USBHS_UEP_T_RES_NAK;
        bulk_in_toggle ^= USBHS_UEP_T_TOG_DATA1;

        ch32uf2_usb_bulk_in_complete();

    }

}

static void attach_usb(void) {

    registers->CONTROL = USBHS_UD_RST_LINK | USBHS_UD_PHY_SUSPENDM;
    registers->INT_FG = 0xff;
    registers->INT_EN = USBHS_UDIE_BUS_RST | USBHS_UDIE_TRANSFER;
    registers->UEP0_DMA = dma_address(control_buffer);
    registers->UEP0_MAX_LEN = sizeof(control_buffer);
    registers->UEP0_TX_LEN = 0;
    registers->UEP0_TX_CTRL = USBHS_UEP_T_RES_NAK;
    registers->UEP_TX_TOG_AUTO = 0;
    registers->UEP_RX_TOG_AUTO = 0;
    registers->UEP_TX_EN = USBHS_UEP0_T_EN | USBHS_UEP2_T_EN;
    registers->UEP_RX_EN = USBHS_UEP0_R_EN | USBHS_UEP1_R_EN;

    #if CH32UF2_USB_HSD_FORCE_FS
        registers->BASE_MODE = USBHS_UD_SPEED_FULL;
    #else
        registers->BASE_MODE = USBHS_UD_SPEED_HIGH;
    #endif

    registers->DEV_AD = 0;

    ch32uf2_usb_bus_reset();

    NVIC_ClearPendingIRQ(CH32UF2_USB_HSD_IRQ);
    
    NVIC_EnableIRQ(CH32UF2_USB_HSD_IRQ);

    registers->CONTROL = USBHS_UD_DEV_EN | USBHS_UD_DMA_EN | USBHS_UD_PHY_SUSPENDM;

}

#if CH32UF2_USB_HS_HSI_CALIBRATION

    bool ch32uf2_usb_hsi_high_speed(void) {
        return ch32uf2_usb_hw_high_speed();
    }

    uint16_t ch32uf2_usb_hsi_frame(void) {

        const uint16_t frame = registers->FRAME_NO;
        return ch32uf2_usb_hw_high_speed() ? frame : frame & 0x7ff;

    }

    void ch32uf2_usb_hsi_detach(void) {

        NVIC_DisableIRQ(CH32UF2_USB_HSD_IRQ);

        // Keep the link disabled while the USB PLL tracks the HSI adjustment.
        registers->CONTROL = USBHS_UD_RST_LINK | USBHS_UD_PHY_SUSPENDM;

    }

    void ch32uf2_usb_hsi_attach(void) {

        attach_usb();

    }

    void ch32uf2_usb_hsi_ack_bulk_out(void) {

        registers->UEP1_RX_CTRL = bulk_out_toggle | USBHS_UEP_R_RES_ACK;

    }

#endif

void ch32uf2_usb_hw_init(void) {

    #if CH32UF2_USB_HS_HSI_CALIBRATION

        #if defined(CH32H41x)
            const bool hsi = (RCC->PLLCFGR2 & RCC_USBHSPLLSRC) == RCC_USBHSPLLSRC_HSI;
        #elif defined(CH32V467)
            const bool hsi = (RCC->CFGR2 & RCC_USBHSPLLSRC) == RCC_USBHSPLLSRC_HSI;
        #elif defined(CH32X315)
            const bool hsi = (RCC->CFGR2 & RCC_USBHSPLLSRCC) == RCC_USBHSPLLSRCC_HSI;
        #endif

        if ( hsi ) {
            ch32uf2_usb_hsi_begin();
        }

    #endif

    attach_usb();

}

__attribute__((interrupt, used, externally_visible)) void USBHS_IRQHandler(void) {
    service_usb();
}

#endif
