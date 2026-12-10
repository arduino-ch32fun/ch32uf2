#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "boards.h"

#ifdef __cplusplus
extern "C" {
#endif

    void board_init(void);
    void board_usb_prepare(void);
    void board_finish_upload(void);
    void board_poll_reset(void);
    bool board_flash_write(uint32_t address, const void* data, uint32_t length);

    uint32_t board_flash_capacity(void);
    
    #if CH32UF2_TEMPORARY_RESET_JUMP
        bool board_commit_upload(void);
        void board_reset_upload(void);
    #endif

#ifdef __cplusplus
}
#endif
