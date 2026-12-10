/*
 * Enter CH32UF2 on two resets within 500 ms. An LED on PA0 keeps
 * blinking while the reset window is open.
 */

#include "ch32uf2_v103.h"

#define CH32UF2_EXAMPLE_LED PA0

static volatile CH32UF2V103TapState tap_state __attribute__((section(".noinit")));

int main(void) {

    SystemInit();

    const bool tap_armed = ch32uf2_v103_arm_double_tap(&tap_state);
    const uint32_t tap_started = funSysTick32();

    funGpioInitAll();
    funPinMode(CH32UF2_EXAMPLE_LED, GPIO_CFGLR_OUT_10Mhz_PP);
    funDigitalWrite(CH32UF2_EXAMPLE_LED, 0);

    uint32_t last_blink = tap_started;
    bool led_on = false;
    bool tap_pending = tap_armed;

    for (;;) {

        const uint32_t now = funSysTick32();

        if ( tap_pending && now - tap_started >= DELAY_MSEC_COUNT(CH32UF2_DOUBLE_TAP_MS) ) {

            ch32uf2_v103_disarm_double_tap(&tap_state);
            tap_pending = false;

        }

        if ( now - last_blink >= DELAY_MSEC_COUNT(250) ) {

            last_blink = now;
            led_on = !led_on;
            
            funDigitalWrite(CH32UF2_EXAMPLE_LED, led_on);

        }

    }

}
