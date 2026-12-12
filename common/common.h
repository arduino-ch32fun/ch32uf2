#pragma once

// Chip and controller selection shared by the C, C++ and assembly sources.

#ifndef CH32UF2_BOARD_CONFIG
    #include <funconfig.h>
#endif

#ifndef CH32UF2_USB_HS

    #if defined(CH32V467)
        #define CH32UF2_USB_HS 1
    #else
        #define CH32UF2_USB_HS 0
    #endif

#endif

#if CH32UF2_USB_HS && !(defined(CH32H417) || defined(CH32V30x_D8C) || defined(CH32V467) || defined(CH32X315) || defined(CH585))
    #error This chip has no supported CH32UF2 high-speed USB controller
#endif

#if CH32UF2_USB_FSDEV && (!defined(CH32V20x) || CH32UF2_USB_HS)
    #error The USB device controller selection requires a CH32V20x full-speed build
#endif

#if defined(CH32V467) && !CH32UF2_USB_HS
    #error CH32V467 uses the USBHS device backend at either speed
#endif

#if defined(CH570) || defined(CH572)
    #define CH32UF2_CH570_572 1
#endif

#if defined(CH571) || defined(CH573)
    #define CH32UF2_CH571_573 1
#endif

#if defined(CH581) || defined(CH582) || defined(CH583)
    #define CH32UF2_CH581_583 1
#endif

#if defined(CH584) || defined(CH585)
    #define CH32UF2_CH584_585 1
#endif

#if defined(CH592)
    #define CH32UF2_CH591_592 1
#endif

#if CH32UF2_CH571_573 || CH32UF2_CH581_583 || CH32UF2_CH584_585 || CH32UF2_CH591_592
    #define CH32UF2_CH5XX_PHYSICAL_BOOT 1
#endif

#if CH32UF2_CH570_572 || CH32UF2_CH5XX_PHYSICAL_BOOT
    #define CH32UF2_CH5XX_LOADER 1
#endif

#if defined(CH32V20x) || defined(CH32V30x) || CH32UF2_CH5XX_LOADER
    #define CH32UF2_COMMON_MAIN 1
#endif

#if CH32UF2_COMMON_MAIN || defined(CH32H417) || defined(CH32UF2_BOARD_CONFIG) || defined(CH32V467) || defined(CH32X315)
    #define CH32UF2_SHARED_USB 1
#endif

#if CH32UF2_VARIABLE_MEMORY || defined(CH32V467)
    #define CH32UF2_RUNTIME_FLASH_SIZE 1
#endif

#if CH32UF2_USB_HS

    #if defined(CH32H417) || defined(CH32X315)

        #define CH32UF2_USB_HSD_IRQ USBHS_IRQn
        #define CH32UF2_USB_HSD_REGISTERS USBHSD

    #elif defined(CH32V467)

        #if defined(CH32UF2_USB_SPEED_FS) || defined(CH32UF2_USB_SPEED_fs)
            #define CH32UF2_USB_HSD_FORCE_FS 1
        #endif

        #if CH32UF2_V467_USB_PORT == 1

            #define CH32UF2_USB_CLOCK_GATE RCC_HBPeriph_USBHS1
            #define CH32UF2_USB_HSD_IRQ USBHS1_IRQn
            #define CH32UF2_USB_HSD_REGISTERS USBHS1D
            #define CH32UF2_USB_UTMI_GATE RCC_UTMI1ON

        #elif CH32UF2_V467_USB_PORT == 2

            #define CH32UF2_USB_CLOCK_GATE RCC_HBPeriph_USBHS2
            #define CH32UF2_USB_HSD_IRQ USBHS2_IRQn
            #define CH32UF2_USB_HSD_REGISTERS USBHS2D
            #define CH32UF2_USB_UTMI_GATE RCC_UTMI2ON

        #else
            #error Select V467 USB port 1 or 2
        #endif

    #elif defined(CH585)

        #define CH32UF2_USB_DMA_MASK 0x1ffffUL
        #define CH32UF2_USB_HSD_IRQ USB2_DEVICE_IRQn
        #define CH32UF2_USB_HSD_REGISTERS ((USBHSD_TypeDef *)0x40009000)

    #endif
    
#endif

#if CH32UF2_USB_HSD_FORCE_FS && !defined(CH32UF2_USB_HSD_REGISTERS)
    #error Forcing full speed requires the H417 or V467 USBHS controller
#endif

#if CH32UF2_USB_HS && !FUNCONF_USE_HSE && !defined(CH32UF2_HSE_VALUE) && !CH32UF2_USB_HSD_FORCE_FS
    #define CH32UF2_USB_HS_HSI_CALIBRATION 1
#endif

#if CH32UF2_USB_HS && defined(CH32V30x)
    #define CH32UF2_USB_BACKEND_HS 1
#elif !CH32UF2_USB_HS && (defined(CH32H417) || (defined(CH32V20x_D8W) && !CH32UF2_USB_FSDEV) || CH32UF2_V20X_USBFS || defined(CH32V30x) || CH32UF2_CH5XX_LOADER)
    #define CH32UF2_USB_BACKEND_FS 1
#elif !CH32UF2_USB_HS && defined(CH32V20x)
    #define CH32UF2_USB_BACKEND_FSDEV 1
#endif
