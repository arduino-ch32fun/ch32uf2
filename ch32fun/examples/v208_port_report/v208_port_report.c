/*
 * Read the installed CH32UF2 marker and print its USB port on USART1
 * TX (PA9) at 115200 baud.
 */

#include <stdio.h>
#include "ch32uf2.h"

int main(void) {

    SystemInit();
    ch32uf2_init();

    if ( !ch32uf2_installed() ) {

        printf("No CH32UF2 marker found.\r\n");

    } else {

        switch ( ch32uf2_usb_port() ) {

            case CH32UF2_USB_PORT_FS:
                printf("CH32UF2 uses USBFS on PB6/PB7.\r\n");
                break;

            case CH32UF2_USB_PORT_FSDEV:
                printf("CH32UF2 uses USBD on PA11/PA12.\r\n");
                break;

            default:
                printf("CH32UF2 installed. USB port unknown.\r\n");
                break;

        }

    }

    for (;;) { }

}
