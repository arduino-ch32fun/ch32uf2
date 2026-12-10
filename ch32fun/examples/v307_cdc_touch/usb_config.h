#pragma once

#include "usb_defines.h"

#define FUSB_EP_SIZE 512
#define FUSB_SPEED USB_SPEED_HIGH
#define FUSB_EP1_MODE USBHS_EP_MODE_TX
#define FUSB_EP2_MODE USBHS_EP_MODE_RX
#define FUSB_EP3_MODE USBHS_EP_MODE_TX
#define FUSB_USER_HANDLERS 1

#define CH32UF2_EXAMPLE_MANUFACTURER u"ch32fun"
#define CH32UF2_EXAMPLE_PRODUCT u"V307 plain ch32fun CDC"
#define CH32UF2_EXAMPLE_SERIAL u"007"

// Reuse the upstream ch32fun CDC demo's USB identity.
static const uint8_t device_descriptor[] = {
    18, 1, 0x00, 0x02, 0x02, 0x00, 0x00, 64,
    0x09, 0x12, 0x35, 0xd0, 0x07, 0x00, 1, 2, 3, 1
};

static const uint8_t config_descriptor[] = {
    9, 2, 67, 0, 2, 1, 0, 0x80, 50,                // Configuration
    9, 4, 0, 0, 1, 0x02, 0x02, 0x01, 0,            // CDC control interface
    5, 0x24, 0x00, 0x10, 0x01,                      // CDC header
    5, 0x24, 0x01, 0x00, 1,                         // Call management
    4, 0x24, 0x02, 0x02,                            // Abstract control management
    5, 0x24, 0x06, 0, 1,                            // CDC interface union
    7, 5, 0x81, 0x03, 64, 0, 1,                     // Notification endpoint
    9, 4, 1, 0, 2, 0x0a, 0, 0, 0,                  // CDC data interface
    7, 5, 0x02, 0x02, 0x00, 0x02, 0,                 // Bulk OUT, 512 bytes
    7, 5, 0x83, 0x02, 0x00, 0x02, 0                  // Bulk IN, 512 bytes
};

static const struct {
    uint8_t length;
    uint8_t type;
    uint16_t language;
} language = {4, 3, 0x0409};

static const struct {
    uint8_t length;
    uint8_t type;
    uint16_t string[sizeof(CH32UF2_EXAMPLE_MANUFACTURER) / 2];
} manufacturer = {sizeof(CH32UF2_EXAMPLE_MANUFACTURER), 3, CH32UF2_EXAMPLE_MANUFACTURER};

static const struct {
    uint8_t length;
    uint8_t type;
    uint16_t string[sizeof(CH32UF2_EXAMPLE_PRODUCT) / 2];
} product = {sizeof(CH32UF2_EXAMPLE_PRODUCT), 3, CH32UF2_EXAMPLE_PRODUCT};

static const struct {
    uint8_t length;
    uint8_t type;
    uint16_t string[sizeof(CH32UF2_EXAMPLE_SERIAL) / 2];
} serial_number = {sizeof(CH32UF2_EXAMPLE_SERIAL), 3, CH32UF2_EXAMPLE_SERIAL};

static const struct descriptor_list_struct {
    uint32_t lIndexValue;
    const uint8_t *addr;
    uint8_t length;
} descriptor_list[] = {
    {0x00000100, device_descriptor, sizeof(device_descriptor)},
    {0x00000200, config_descriptor, sizeof(config_descriptor)},
    {0x00000300, (const uint8_t *)&language, 4},
    {0x04090301, (const uint8_t *)&manufacturer, sizeof(CH32UF2_EXAMPLE_MANUFACTURER)},
    {0x04090302, (const uint8_t *)&product, sizeof(CH32UF2_EXAMPLE_PRODUCT)},
    {0x04090303, (const uint8_t *)&serial_number, sizeof(CH32UF2_EXAMPLE_SERIAL)}
};

#define DESCRIPTOR_LIST_ENTRIES (sizeof(descriptor_list) / sizeof(descriptor_list[0]))
