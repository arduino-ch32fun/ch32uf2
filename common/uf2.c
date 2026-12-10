#include "common.h"

#if CH32UF2_SHARED_USB

#include "board_api.h"
#include "uf2.h"
#include <string.h>

#if !CH32UF2_RUNTIME_FLASH_SIZE
    uint32_t board_flash_capacity(void) {
        return CH32UF2_FLASH_SIZE;
    }
#endif

_Static_assert(__builtin_strlen(CH32UF2_VOLUME_LABEL) == 11, "FAT labels must be 11 bytes");

enum {
    ROOT_ENTRIES = 64,
    ROOT_SECTORS = ROOT_ENTRIES * 32 / 512,
    FAT_SECTORS = (CH32UF2_NUM_BLOCKS + 255) / 256,
    ROOT_SECTOR = 1 + 2 * FAT_SECTORS,
    DATA_SECTOR = ROOT_SECTOR + ROOT_SECTORS,
};

#ifndef CH32UF2_FLASH_SIZE_TEXT

    #define CH32UF2_STRING_INNER(value) #value
    #define CH32UF2_STRING(value) CH32UF2_STRING_INNER(value)
    #define CH32UF2_FLASH_SIZE_TEXT CH32UF2_STRING(CH32UF2_FLASH_SIZE)

#endif

#define CH32UF2_INFO_PREFIX \
    "CH32UF2\r\n" \
    "Board-ID: " CH32UF2_BOARD_ID "\r\n" \
    "Flash-Size: "
#define CH32UF2_INFO_SUFFIX "\r\n" "URL: " CH32UF2_PROJECT_URL "\r\n"

static uint16_t volume_info(uint8_t* data) {

    #if CH32UF2_RUNTIME_FLASH_SIZE

        uint32_t capacity = board_flash_capacity();
        uint16_t digits = 1;

        for ( uint32_t remaining = capacity; remaining >= 10; remaining /= 10 ) {
            ++digits;
        }

        const uint16_t prefix_length = sizeof(CH32UF2_INFO_PREFIX) - 1;
        const uint16_t suffix_offset = prefix_length + digits;

        if ( data ) {

            memcpy(data, CH32UF2_INFO_PREFIX, prefix_length);

            for ( uint16_t pos = suffix_offset; pos > prefix_length; ) {

                data[--pos] = '0' + capacity % 10;
                capacity /= 10;

            }

            memcpy(data + suffix_offset, CH32UF2_INFO_SUFFIX, sizeof(CH32UF2_INFO_SUFFIX) - 1);
        }

        return suffix_offset + sizeof(CH32UF2_INFO_SUFFIX) - 1;

    #else

        static const char info[] = CH32UF2_INFO_PREFIX CH32UF2_FLASH_SIZE_TEXT CH32UF2_INFO_SUFFIX;

        if ( data ) {
            memcpy(data, info, sizeof(info) - 1);
        }

        return sizeof(info) - 1;

    #endif

}

#if CH32UF2_TEMPORARY_RESET_JUMP
    __attribute__((weak)) void board_reset_upload(void) {}
#endif

static void put16(uint8_t* p, uint16_t value) {

    p[0] = value;
    p[1] = value >> 8;

}

void uf2_read_block(uint32_t block, uint8_t* data) {

    memset(data, 0, 512);

    if ( block == 0 ) {

        const uint8_t jump[] = {0xeb, 0x3c, 0x90};

        memcpy(data, jump, sizeof(jump));

        memcpy(data + 3, "CH32UF2 ", 8);

        put16(data + 11, 512);

        data[13] = 1;

        put16(data + 14, 1);

        data[16] = 2;

        put16(data + 17, ROOT_ENTRIES);

        if ( CH32UF2_NUM_BLOCKS <= 0xffff ) {

            put16(data + 19, (uint16_t)CH32UF2_NUM_BLOCKS);

        } else {

            uint32_t sectors = CH32UF2_NUM_BLOCKS;

            memcpy(data + 32, &sectors, sizeof(sectors));

        }

        data[21] = 0xf8;

        put16(data + 22, FAT_SECTORS);
        put16(data + 24, 1);
        put16(data + 26, 1);

        data[36] = 0x80;
        data[38] = 0x29;

        memcpy(data + 39, "UF2 ", 4);

        memcpy(data + 43, CH32UF2_VOLUME_LABEL, 11);
        memcpy(data + 54, "FAT16   ", 8);

        put16(data + 510, 0xaa55);

    } else if ( block == 1 || block == 1 + FAT_SECTORS ) {

        put16(data, 0xfff8);
        put16(data + 2, 0xffff);
        put16(data + 4, 0xffff);

    } else if ( block == ROOT_SECTOR ) {

        memcpy(data, CH32UF2_VOLUME_LABEL, 11);

        data[11] = 8;

        memcpy(data + 32, "INFO_UF2TXT", 11);

        data[43] = 1;

        put16(data + 58, 2);
        put16(data + 60, volume_info(NULL));

    } else if ( block == DATA_SECTOR ) {

        volume_info(data);

    }

}

int uf2_write_block(uint32_t block, uint8_t* data, WriteState* state) {

    (void)block;
    const UF2_Block* uf = (const UF2_Block*)data;

    if ( uf->magicStart0 != CH32UF2_MAGIC_START0 || uf->magicStart1 != CH32UF2_MAGIC_START1 || uf->magicEnd != CH32UF2_MAGIC_END ) {

        return -1;

    }

    const uint32_t expected = CH32UF2_FLASH_APP_START + uf->blockNo * 256;

    if ( state->aborted
        || uf->flags != CH32UF2_FLAG_FAMILYID
        || uf->familyID != CH32UF2_FAMILY_ID
        || uf->payloadSize != 256
        || !uf->numBlocks
        || uf->numBlocks > board_flash_capacity() / 256
        || uf->blockNo >= uf->numBlocks
        || uf->targetAddr != expected
        || (state->numBlocks && state->numBlocks != uf->numBlocks)
    ) {

        state->aborted = true;

        return -1;

    }

    state->numBlocks = uf->numBlocks;
    const unsigned pos = uf->blockNo / 8;
    const uint8_t mask = 1u << (uf->blockNo % 8);

    if ( !board_flash_write(uf->targetAddr, uf->data, 256)) {

        state->aborted = true;
        
        return CH32UF2_WRITE_FAILED;

    }

    if ( !(state->writtenMask[pos] & mask)) {

        state->writtenMask[pos] |= mask;
        ++state->numWritten;

    }

    return 512;

}

#endif
