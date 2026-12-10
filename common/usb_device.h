#pragma once

#include "common.h"

#include <stdbool.h>
#include <stdint.h>

#define CH32UF2_EP0_SIZE 64
#define CH32UF2_BULK_SIZE (CH32UF2_USB_HS ? 512 : 64)

typedef struct __attribute__((packed)) {
    uint8_t type;
    uint8_t request;
    uint16_t value;
    uint16_t index;
    uint16_t length;
} CH32UF2Setup;

#ifdef __cplusplus
extern "C" {
#endif

    void ch32uf2_usb_init(void);

    void ch32uf2_usb_bus_reset(void);
    void ch32uf2_usb_setup_received(const CH32UF2Setup* setup);
    void ch32uf2_usb_ep0_in_complete(void);
    void ch32uf2_usb_bulk_in_complete(void);
    void ch32uf2_usb_bulk_out_complete(uint16_t length);

    void ch32uf2_usb_hw_init(void);
    void ch32uf2_usb_hw_set_address(uint8_t address);
    void ch32uf2_usb_hw_ep0_in(const void* data, uint16_t length);
    void ch32uf2_usb_hw_ep0_out(void);
    void ch32uf2_usb_hw_ep0_stall(void);
    void ch32uf2_usb_hw_bulk_in(const void* data, uint16_t length);
    void ch32uf2_usb_hw_bulk_out(void* data, uint16_t length);
    void ch32uf2_usb_hw_bulk_reset(void);

    #if CH32UF2_USB_HS && defined(CH32UF2_USB_HSD_REGISTERS)
        bool ch32uf2_usb_hw_high_speed(void);
    #endif

#ifdef __cplusplus
}
#endif
