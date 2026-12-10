#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

    void ch32uf2_usb_hsi_begin(void);
    void ch32uf2_usb_hsi_service(void);
    void ch32uf2_usb_hsi_bus_reset(void);
    void ch32uf2_usb_hsi_bulk_reset(void);
    bool ch32uf2_usb_hsi_hold_bulk_out(void);

    // The backend returns UINT16_MAX when the link is not high speed.
    uint16_t ch32uf2_usb_hsi_frame(void);
    void ch32uf2_usb_hsi_detach(void);
    void ch32uf2_usb_hsi_attach(void);
    void ch32uf2_usb_hsi_ack_bulk_out(void);

#ifdef __cplusplus
}
#endif
