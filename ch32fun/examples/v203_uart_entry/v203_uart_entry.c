/*
 * Enter CH32UF2 when USART1 receives an uppercase B at 115200 baud.
 * Connect the 3.3 V UART to PA9 (TX), PA10 (RX), and ground.
 */

#include <stdio.h>
#include "ch32uf2.h"

int main(void) {

    SystemInit();
    funGpioInitAll();
    funDigitalWrite(PA10, 1);
    funPinMode(PA10, GPIO_CFGLR_IN_PUPD);

    USART1->CTLR1 |= USART_CTLR1_RE;

    printf("Send B to enter CH32UF2.\r\n");

    for (;;) {

        if ( !(USART1->STATR & USART_FLAG_RXNE) ) {

            continue;

        }

        const uint8_t command = (uint8_t)USART1->DATAR;

        if ( command == 'B' && !ch32uf2_enter() ) {

            printf("CH32UF2 marker not found.\r\n");

        }
        
    }

}
