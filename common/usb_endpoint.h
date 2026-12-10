#pragma once

// Common response encodings. CH572 packs RX and TX into one register.
enum {
    EP_ACK = 0,
    EP_NAK = 2,
    EP_STALL = 3,
    EP_RESPONSE_MASK = 3,
};

enum {
    USB_IRQ_BUS_RESET = 1 << 0,
    USB_IRQ_TRANSFER = 1 << 1,
    USB_IRQ_SUSPEND = 1 << 2,
    USB_IRQ_SETUP = 1 << 5,
    USB_TOKEN_OUT = 0 << 4,
    USB_TOKEN_SOF = 1 << 4,
    USB_TOKEN_IN = 2 << 4,
    USB_TOKEN_SETUP = 3 << 4,
    USB_TOKEN_MASK = 3 << 4,
    USB_TOKEN_TOGGLE_OK = 1 << 6,
    USB_ENDPOINT_MASK = 0x0f,
};

enum {
    USB_IRQ_HOST_SOF = 1 << 3,
    USB_IRQ_FIFO_OVERFLOW = 1 << 4,
    USB_FS_CLEAR_FIFO = 1 << 1,
    USB_FS_RESET_ENGINE = 1 << 2,
    USB_FS_DMA_ENABLE = 1 << 0,
    USB_FS_NAK_WHILE_BUSY = 1 << 3,
    USB_FS_DEVICE_PULLUP_ENABLE = 1 << 5,
    USB_FS_PORT_ENABLE = 1 << 0,
    USB_FS_PORT_PULLDOWN_DISABLE = 1 << 7,
    USB_FS_ENDPOINT_1_RX_ENABLE = 1 << 7,
    USB_FS_ENDPOINT_2_TX_ENABLE = 1 << 2,
};
