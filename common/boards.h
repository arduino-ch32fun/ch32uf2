#pragma once

#include "common.h"

// A port can set chip-specific values before the common defaults are applied.

#ifdef CH32UF2_BOARD_CONFIG
    #include CH32UF2_BOARD_CONFIG
#else
    #include "ch32fun.h"
#endif

#include "volume_label.h"
#include "uf2_family_ids.h"

#ifndef CH32UF2_BOARD_ID
    #define CH32UF2_BOARD_ID CH32UF2_PACKAGE
#endif

#ifndef CH32UF2_PROJECT_URL
    #define CH32UF2_PROJECT_URL "https://github.com/arduino-ch32fun/ch32uf2"
#endif

#ifndef CH32UF2_NUM_BLOCKS
    #define CH32UF2_NUM_BLOCKS 8192
#endif

#ifndef CH32UF2_FLASH_APP_START
    #define CH32UF2_FLASH_APP_START 0
#endif

#if defined(CH32H41x) || defined(CH32V20x) || defined(CH32V30x) || defined(CH32V467) || defined(CH32X315) || CH32UF2_CH5XX_LOADER
    #define CH32UF2_TEMPORARY_RESET_JUMP 1
#endif

#ifndef CH32UF2_RESET_DELAY_MS
    #define CH32UF2_RESET_DELAY_MS 500
#endif

#ifndef CH32UF2_FAMILY_ID

    #if defined(CH32H41x)
        #define CH32UF2_FAMILY_ID CH32UF2_FAMILY_CH32H41X
    #elif defined(CH32V10x)
        #define CH32UF2_FAMILY_ID CH32UF2_FAMILY_CH32V103
    #elif defined(CH32V407) || defined(CH32V467)
        #define CH32UF2_FAMILY_ID CH32UF2_FAMILY_CH32V4X7
    #elif defined(CH32X03x)
        #define CH32UF2_FAMILY_ID CH32UF2_FAMILY_CH32X03X
    #elif defined(CH32X315)
        #define CH32UF2_FAMILY_ID CH32UF2_FAMILY_CH32X3X5
    #elif CH32UF2_CH570_572
        #define CH32UF2_FAMILY_ID CH32UF2_FAMILY_CH570_572
    #elif CH32UF2_CH571_573
        #define CH32UF2_FAMILY_ID CH32UF2_FAMILY_CH571_573
    #elif CH32UF2_CH581_583
        #define CH32UF2_FAMILY_ID CH32UF2_FAMILY_CH581_583
    #elif CH32UF2_CH591_592
        #define CH32UF2_FAMILY_ID CH32UF2_FAMILY_CH591_592
    #elif CH32UF2_CH584_585
        #define CH32UF2_FAMILY_ID CH32UF2_FAMILY_CH584_585
    #else
        #define CH32UF2_FAMILY_ID CH32UF2_FAMILY_CH32V
    #endif

#endif

#if !defined(CH32UF2_USB_VID) && !defined(CH32UF2_USB_PID) && __has_include("usb_ids.h")
    #include "usb_ids.h"
#endif

#ifndef CH32UF2_USB_VID
    #define CH32UF2_USB_VID 0x1209
#endif

#ifndef CH32UF2_USB_PID
    #define CH32UF2_USB_PID 0x0003
#endif

#ifndef CH32UF2_USB_MANUFACTURER
    #define CH32UF2_USB_MANUFACTURER "CH32UF2"
#endif

#ifndef CH32UF2_USB_PRODUCT
    #define CH32UF2_USB_PRODUCT CH32UF2_PACKAGE " CH32UF2"
#endif
