#include "common.h"
#include "../ch32fun/ch32uf2_marker.h"

#if defined(CH32V467)

    #if CH32UF2_V467_USB_PORT == 1
        #define CH32UF2_LOADER_PORT CH32UF2_USB_PORT_USB1
    #else
        #define CH32UF2_LOADER_PORT CH32UF2_USB_PORT_USB2
    #endif

#elif CH32UF2_USB_HS
    #define CH32UF2_LOADER_PORT CH32UF2_USB_PORT_HS

#elif CH32UF2_USB_BACKEND_FSDEV
    #define CH32UF2_LOADER_PORT CH32UF2_USB_PORT_FSDEV

#else
    #define CH32UF2_LOADER_PORT CH32UF2_USB_PORT_FS
    
#endif

__attribute__((used, section(".uf2_marker")))
const uint32_t uf2_marker = CH32UF2_MARKER_WORD(CH32UF2_LOADER_PORT);
