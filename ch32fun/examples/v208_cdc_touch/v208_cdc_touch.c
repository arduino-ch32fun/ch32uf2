/*
 * Enter CH32UF2 with two resets within 500 ms or a 1200-baud CDC DTR
 * drop. Build for the V208 USB port used by the installed loader.
 */

#include <stdio.h>
#include "ch32uf2_cdc_touch.h"

#ifdef CH32UF2_EXAMPLE_FSDEV
    #include "usbd.h"

    #define CH32UF2_EXAMPLE_USB_PORT CH32UF2_USB_PORT_FSDEV
    #define CH32UF2_EXAMPLE_USB_STATE USBDCTX
    #define CH32UF2_EXAMPLE_USB_FIELD(name) USBD_ ## name
    #define CH32UF2_EXAMPLE_USB_SETUP USBDSetup
#else
    #include "fsusb.h"

    #define CH32UF2_EXAMPLE_USB_PORT CH32UF2_USB_PORT_FS
    #define CH32UF2_EXAMPLE_USB_STATE USBFSCTX
    #define CH32UF2_EXAMPLE_USB_FIELD(name) USBFS_ ## name
    #define CH32UF2_EXAMPLE_USB_SETUP USBFSSetup
#endif

enum {

    CH32UF2_CDC_LINE_CODING_LENGTH = 7,
    CH32UF2_CDC_REQUEST_OUT = 0x21,
    CH32UF2_CDC_REQUEST_IN = 0xa1,
    CH32UF2_CDC_DTR = 1

};

static CH32UF2Touch touch;
static volatile uint32_t now_ms;
// USBD copies EP0 replies in 16-bit words. Pad the 7-byte CDC payload.
static _Alignas(2) uint8_t line_coding[8] = {0x00, 0xc2, 0x01, 0x00, 0, 0, 8}; // 115200, 8N1

int HandleSetupCustom(struct _USBState* usb, int request) {

    const uint32_t index_value = usb->CH32UF2_EXAMPLE_USB_FIELD(IndexValue);
    const uint8_t request_type = usb->CH32UF2_EXAMPLE_USB_FIELD(SetupReqType);
    const uint16_t length = usb->CH32UF2_EXAMPLE_USB_FIELD(SetupReqLen);

    if ( index_value >> 16 ) {

        return 0;

    }

    if ( request == CDC_SET_LINE_CODING && request_type == CH32UF2_CDC_REQUEST_OUT && length == CH32UF2_CDC_LINE_CODING_LENGTH ) {

        #ifdef CH32UF2_EXAMPLE_FSDEV
            // Upstream USBD stages EP0 data from this pointer before the OUT packet.
            usb->pCtrlPayloadPtr = line_coding;
        #else
            usb->pCtrlPayloadPtr = NULL;
        #endif

        return CH32UF2_CDC_LINE_CODING_LENGTH;

    }

    if ( request == CDC_GET_LINE_CODING && request_type == CH32UF2_CDC_REQUEST_IN && length ) {

        usb->pCtrlPayloadPtr = line_coding;

        return length < CH32UF2_CDC_LINE_CODING_LENGTH ? length : CH32UF2_CDC_LINE_CODING_LENGTH;

    }

    if ( request == CDC_SET_LINE_CTLSTE && request_type == CH32UF2_CDC_REQUEST_OUT && !length ) {

        ch32uf2_touch_line_state(&touch, (index_value & CH32UF2_CDC_DTR) != 0, now_ms);

        return -1;

    }

    return 0;

}

void HandleDataOut(struct _USBState* usb, int endpoint, uint8_t* data, int length) {

    if ( endpoint != 0 || length != CH32UF2_CDC_LINE_CODING_LENGTH ||
         usb->CH32UF2_EXAMPLE_USB_FIELD(SetupReqCode) != CDC_SET_LINE_CODING ||
         usb->CH32UF2_EXAMPLE_USB_FIELD(SetupReqType) != CH32UF2_CDC_REQUEST_OUT ) {

        return;

    }

    for ( unsigned i = 0; i < CH32UF2_CDC_LINE_CODING_LENGTH; ++i ) {
        line_coding[i] = data[i];
    }

    const uint32_t baud = (uint32_t)data[0] | (uint32_t)data[1] << 8 | (uint32_t)data[2] << 16 | (uint32_t)data[3] << 24;

    ch32uf2_touch_line_coding(&touch, baud);

    usb->CH32UF2_EXAMPLE_USB_FIELD(SetupReqLen) = 0;

}

int HandleInRequest(struct _USBState* usb, int endpoint, uint8_t* data, int length) {

    return 0;

}

int main(void) {

    SystemInit();
    ch32uf2_init();

    const CH32UF2UsbPort loader_port = ch32uf2_touch_init(&touch);

    if ( loader_port != CH32UF2_USB_PORT_UNKNOWN && loader_port != CH32UF2_EXAMPLE_USB_PORT ) {

        printf("CH32UF2 USB port differs. Rebuild with the other USB_PORT.\r\n");
        for (;;) { }

    }

    CH32UF2_EXAMPLE_USB_SETUP();
    printf("Open and close USB CDC at 1200 baud to enter CH32UF2.\r\n");

    const uint32_t ticks_per_ms = DELAY_MSEC_COUNT(1);
    uint32_t last_tick = funSysTick32();

    for (;;) {

        const uint32_t elapsed_ms = (funSysTick32() - last_tick) / ticks_per_ms;
        last_tick += elapsed_ms * ticks_per_ms;

        // USB callbacks run in an interrupt and share the touch state.
        __disable_irq();

        now_ms += elapsed_ms;

        if ( !CH32UF2_EXAMPLE_USB_STATE.CH32UF2_EXAMPLE_USB_FIELD(DevConfig) ) {

            ch32uf2_touch_reset(&touch);

        }

        ch32uf2_touch_poll(&touch, now_ms);

        __enable_irq();

    }

}
