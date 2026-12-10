#pragma once

#include <stdbool.h>
#include <stdint.h>

// The last four bytes of system flash contain "CUF" and a port tag.
#define CH32UF2_MARKER_SIGNATURE 0x00465543UL
#define CH32UF2_MARKER_LEGACY 0x32465543UL
#define CH32UF2_MARKER_WORD(port) (CH32UF2_MARKER_SIGNATURE | ((uint32_t)(port) << 24))

typedef enum {
    CH32UF2_USB_PORT_UNKNOWN = 0,
    CH32UF2_USB_PORT_FS = 'F',
    CH32UF2_USB_PORT_FSDEV = 'D',
    CH32UF2_USB_PORT_HS = 'H',
    CH32UF2_USB_PORT_USB1 = 'A',
    CH32UF2_USB_PORT_USB2 = 'B',
} CH32UF2UsbPort;

static inline CH32UF2UsbPort ch32uf2_marker_port(uint32_t marker) {

    if ( (marker & 0x00ffffffUL) == CH32UF2_MARKER_SIGNATURE ) {

        switch (marker >> 24) {
            case CH32UF2_USB_PORT_FS:
                return CH32UF2_USB_PORT_FS;

            case CH32UF2_USB_PORT_FSDEV:
                return CH32UF2_USB_PORT_FSDEV;
                
            case CH32UF2_USB_PORT_HS:
                return CH32UF2_USB_PORT_HS;

            case CH32UF2_USB_PORT_USB1:
                return CH32UF2_USB_PORT_USB1;

            case CH32UF2_USB_PORT_USB2:
                return CH32UF2_USB_PORT_USB2;
                
        }

    }
    
    return CH32UF2_USB_PORT_UNKNOWN;
}

static inline bool ch32uf2_marker_valid(uint32_t marker) {
    return marker == CH32UF2_MARKER_LEGACY || ch32uf2_marker_port(marker) != CH32UF2_USB_PORT_UNKNOWN;
}
