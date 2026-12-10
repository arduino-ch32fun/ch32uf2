#pragma once

#include <stddef.h>

#ifndef __packed
    #define __packed __attribute__((packed))
#endif

#ifdef __cplusplus
extern "C" {
#endif

    void *memcpy(void *destination, const void *source, size_t size);
    void *memset(void *destination, int byte, size_t size);
    void *memmove(void *destination, const void *source, size_t size);
    int memcmp(const void *left, const void *right, size_t size);
    void *memchr(const void *data, int byte, size_t size);
    size_t strlen(const char *text);
    size_t strnlen(const char *text, size_t size);
    char *strchr(const char *text, int byte);

#ifdef __cplusplus
}
#endif
