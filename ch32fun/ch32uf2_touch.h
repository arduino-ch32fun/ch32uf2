#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t baud;
    uint32_t started;
    bool dtr;
    bool pending;
} CH32UF2Touch;

static inline void ch32uf2_touch_reset(CH32UF2Touch *touch) {

    touch->baud = 0;
    touch->started = 0;
    touch->dtr = false;
    touch->pending = false;

}

static inline void ch32uf2_touch_line_coding(CH32UF2Touch *touch, uint32_t baud) {

    touch->baud = baud;

    if ( baud != 1200 ) {
        touch->pending = false;
    }

}

static inline void ch32uf2_touch_line_state(CH32UF2Touch *touch, bool dtr, uint32_t now_ms) {

    if ( dtr ) {

        touch->pending = false;
        
    } else if ( touch->dtr && touch->baud == 1200 ) {

        touch->started = now_ms;
        touch->pending = true;

    }

    touch->dtr = dtr;

}

// Poll from foreground USB service. Keep the link up long enough for the
// CDC control transfer to complete, including when the millisecond clock wraps.
static inline bool ch32uf2_touch_ready(CH32UF2Touch *touch, uint32_t now_ms) {

    if ( !touch->pending || (uint32_t)(now_ms - touch->started) < 100 ) {
        return false;
    }

    touch->pending = false;
    
    return true;

}
