#if defined(CH32H417) || defined(CH32UF2_FREESTANDING) || defined(CH32V467) || defined(CH32X315)

#include <string.h>

void *memcpy(void *destination, const void *source, size_t size) {

    unsigned char *output = destination;
    const unsigned char *input = source;

    while (size--) {
        *output++ = *input++;
    }

    return destination;

}

__attribute__((used)) void *memset(void *destination, int byte, size_t size) {

    unsigned char *output = destination;

    while (size--) {
        *output++ = (unsigned char)byte;
    }

    return destination;
}

int memcmp(const void *left, const void *right, size_t size) {

    const unsigned char *left_bytes = left;
    const unsigned char *right_bytes = right;

    for (size_t index = 0; index < size; ++index) {

        if (left_bytes[index] != right_bytes[index]) {
            return left_bytes[index] - right_bytes[index];
        }
        
    }
    return 0;
}

#endif
