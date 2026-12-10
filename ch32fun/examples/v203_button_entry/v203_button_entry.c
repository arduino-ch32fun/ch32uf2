/*
 * Enter CH32UF2 from a running application when a switch shorts PA0
 * to ground.
 */

#include "ch32uf2.h"

#define CH32UF2_EXAMPLE_BUTTON PA0

int main(void) {

    SystemInit();
    funGpioInitAll();
    funDigitalWrite(CH32UF2_EXAMPLE_BUTTON, 1);
    funPinMode(CH32UF2_EXAMPLE_BUTTON, GPIO_CFGLR_IN_PUPD);

    for (;;) {

        if ( funDigitalRead(CH32UF2_EXAMPLE_BUTTON) ) {

            continue;

        }

        Delay_Ms(25);

        if ( !funDigitalRead(CH32UF2_EXAMPLE_BUTTON) ) {

            ch32uf2_enter();

            // Wait for release if the loader is missing.
            while ( !funDigitalRead(CH32UF2_EXAMPLE_BUTTON) ) {
                Delay_Ms(1);
            }

        }
        
    }

}
