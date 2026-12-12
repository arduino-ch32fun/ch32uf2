#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
    extern "C" {
#endif

void ch32uf2_usb_hsi_ack_bulk_out(void);
void ch32uf2_usb_hsi_attach(void);
void ch32uf2_usb_hsi_begin(void);
void ch32uf2_usb_hsi_bulk_reset(void);
void ch32uf2_usb_hsi_bus_reset(void);
void ch32uf2_usb_hsi_detach(void);

// Frame number in bits 10:0, microframe in bits 15:13 (zero at full speed).
uint16_t ch32uf2_usb_hsi_frame(void);
bool ch32uf2_usb_hsi_high_speed(void);
bool ch32uf2_usb_hsi_hold_bulk_out(void);
void ch32uf2_usb_hsi_service(void);

#ifdef __cplusplus
    }
#endif
