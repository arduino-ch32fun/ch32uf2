#include "common.h"

#if CH32UF2_COMMON_MAIN

#include "board_api.h"
#include "usb_device.h"
#include "usb_hsi_calibration.h"

__attribute__((weak)) void board_poll_reset(void) {

}

int main(void) {

    board_init();

    board_usb_prepare();

    ch32uf2_usb_init();

    for (;;) {

        #if CH32UF2_USB_HS_HSI_CALIBRATION
            ch32uf2_usb_hsi_service();
        #endif

        board_poll_reset();
        
    }

}

#endif
