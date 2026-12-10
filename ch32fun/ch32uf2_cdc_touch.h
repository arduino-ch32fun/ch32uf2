#pragma once

#include "ch32uf2.h"
#include "ch32uf2_touch.h"

// Start CDC on the controller reported by the installed loader.
static inline CH32UF2UsbPort ch32uf2_touch_init(CH32UF2Touch* touch) {

    ch32uf2_touch_reset(touch);
    
    return ch32uf2_usb_port();

}

// Feed its CDC line-coding and DTR events to the touch detector, then call
// this function from foreground code after servicing USB.
static inline bool ch32uf2_touch_poll(CH32UF2Touch* touch, uint32_t now_ms) {

    return ch32uf2_touch_ready(touch, now_ms) && ch32uf2_enter();

}
