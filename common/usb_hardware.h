#pragma once

#include "common.h"
#include "ch32fun.h"

#if defined(CH585) && CH32UF2_USB_HS

// CH585 USB2 device register layout, matching ch5xxhw.h R*_U2EP registers.
// Only endpoints used by the shared MSC driver are named here.
typedef struct {
    volatile uint8_t CONTROL, BASE_MODE, INT_EN, DEV_AD;
    uint32_t reserved04;
    volatile uint8_t INT_FG, INT_ST, MIS_ST;
    uint8_t reserved0b;
    volatile uint16_t FRAME_NO, BUS;
    volatile uint16_t UEP_TX_EN, UEP_RX_EN, UEP_TX_TOG_AUTO, UEP_RX_TOG_AUTO;
    uint32_t reserved18[2];
    volatile uint32_t UEP0_DMA, UEP1_RX_DMA;
    uint32_t reserved28[7];
    volatile uint32_t UEP2_TX_DMA;
    uint32_t reserved48[5];
    volatile uint32_t UEP0_MAX_LEN, UEP1_MAX_LEN;
    uint32_t reserved64[6];
    volatile uint16_t UEP0_RX_LEN;
    uint16_t reserved7e;
    volatile uint16_t UEP1_RX_LEN;
    uint16_t reserved82;
    uint32_t reserved84[6];
    volatile uint16_t UEP0_TX_LEN;
    volatile uint8_t UEP0_TX_CTRL, UEP0_RX_CTRL;
    volatile uint16_t UEP1_TX_LEN;
    volatile uint8_t UEP1_TX_CTRL, UEP1_RX_CTRL;
    volatile uint16_t UEP2_TX_LEN;
    volatile uint8_t UEP2_TX_CTRL, UEP2_RX_CTRL;
} USBHSD_TypeDef;

_Static_assert(__builtin_offsetof(USBHSD_TypeDef, UEP2_TX_DMA) == 0x44, "USB2 DMA layout");
_Static_assert(__builtin_offsetof(USBHSD_TypeDef, UEP0_TX_LEN) == 0x9c, "USB2 control layout");
#define USBHS_UEP0_T_EN RB_EP0_EN
#define USBHS_UEP2_T_EN RB_EP2_EN
#define USBHS_UEP0_R_EN RB_EP0_EN
#define USBHS_UEP1_R_EN RB_EP1_EN

#endif

#ifndef CH32UF2_USB_DMA_MASK
    #define CH32UF2_USB_DMA_MASK UINTPTR_MAX
#endif
