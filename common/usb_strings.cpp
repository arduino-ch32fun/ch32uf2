#include "usb_strings.h"
#include "boards.h"
#include "usb_protocol.h"

#if defined(CH32V10x)

namespace {

template <unsigned size>
struct UsbString {

    static_assert(size <= 32, "USB string must fit one EP0 packet");
    
    uint8_t length, type;
    char16_t characters[size - 1];

    constexpr UsbString(const char16_t (&text)[size]) : length(2 * size), type(USB_DESCRIPTOR_STRING), characters{} {

        for (unsigned index = 0; index < size - 1; ++index) {
            characters[index] = text[index];
        }

    }

};

struct StringDescriptors {
    uint8_t offsets[4];
    uint8_t language[4];
    UsbString<sizeof(CH32UF2_USB_MANUFACTURER)> manufacturer;
    UsbString<sizeof(CH32UF2_USB_PRODUCT)> product;
};

constexpr StringDescriptors descriptors __attribute__((aligned(2))) {
    {__builtin_offsetof(StringDescriptors, language),
     __builtin_offsetof(StringDescriptors, manufacturer),
     __builtin_offsetof(StringDescriptors, product), 0},
    {4, USB_DESCRIPTOR_STRING, 0x09, 0x04},
    u"" CH32UF2_USB_MANUFACTURER,
    u"" CH32UF2_USB_PRODUCT,
};

}

const uint8_t* ch32uf2_usb_string(unsigned index) {

    if ( index > USB_STRING_PRODUCT ) {
        return nullptr;
    }

    // A single PC-relative base works from system flash, the boot alias, or SRAM.
    const uint8_t* base;

    __asm__ (".option push\n\t.option norelax\n"
             "1: auipc %0, %%pcrel_hi(%1)\n\taddi %0, %0, %%pcrel_lo(1b)\n\t.option pop"
             : "=r" (base) : "i" (&descriptors));

    return base + base[index];

}

#else

namespace {

    // Each UTF-16 descriptor includes a two-byte header. The compiler appends a
    // null to each literal, and the wire length excludes it.
    #define CH32UF2_USB_STRING_DESCRIPTOR(name, text) \
        static_assert(sizeof(text) <= 32, "USB string must fit one EP0 packet"); \
        const struct { \
            uint8_t length; \
            uint8_t type; \
            char16_t characters[sizeof(text)]; \
        } name = {2 * sizeof(text), USB_DESCRIPTOR_STRING, u"" text}

    const uint8_t language[] = {4, USB_DESCRIPTOR_STRING, 0x09, 0x04};

    CH32UF2_USB_STRING_DESCRIPTOR(manufacturer, CH32UF2_USB_MANUFACTURER);
    CH32UF2_USB_STRING_DESCRIPTOR(product, CH32UF2_USB_PRODUCT);

    #undef CH32UF2_USB_STRING_DESCRIPTOR

}

const uint8_t* ch32uf2_usb_string(unsigned index) {

    switch ( index ) {
        case USB_STRING_LANGUAGE:
            return language;

        case USB_STRING_MANUFACTURER:
            return reinterpret_cast<const uint8_t*>(&manufacturer);

        case USB_STRING_PRODUCT:
            return reinterpret_cast<const uint8_t*>(&product);
            
        default:
            return nullptr;
    }

}

#endif
