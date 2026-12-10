#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "boards.h"

#define CH32UF2_MAGIC_START0 0x0a324655UL
#define CH32UF2_MAGIC_START1 0x9e5d5157UL
#define CH32UF2_MAGIC_END 0x0ab16f30UL
#define CH32UF2_FLAG_NOFLASH 0x00000001UL
#define CH32UF2_FLAG_FAMILYID 0x00002000UL
#define CH32UF2_WRITE_FAILED (-2)

#define CH32UF2_MAX_BLOCKS (CH32UF2_FLASH_SIZE / 256)

typedef struct {
    uint32_t numBlocks;
    uint32_t numWritten;
    bool aborted;
    uint8_t writtenMask[(CH32UF2_MAX_BLOCKS + 7) / 8];
} WriteState;

typedef struct {
    uint32_t magicStart0;
    uint32_t magicStart1;
    uint32_t flags;
    uint32_t targetAddr;
    uint32_t payloadSize;
    uint32_t blockNo;
    uint32_t numBlocks;
    uint32_t familyID;
    uint8_t data[476];
    uint32_t magicEnd;
} UF2_Block;

#ifdef __cplusplus
extern "C" {
#endif

    void uf2_read_block(uint32_t block, uint8_t* data);
    int uf2_write_block(uint32_t block, uint8_t* data, WriteState* state);

#ifdef __cplusplus
}
#endif
