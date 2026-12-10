#include "common.h"

#if defined(CH32H417) || defined(CH32X03x)

/* Copied to application flash during an update. CH32X03x and CH32H41x need
 * the reset to remap system memory at zero before running the loader.
 */
.section .rodata.ch32uf2_recovery_system_reset,"a",@progbits
.balign 4
.global ch32uf2_recovery_system_reset
.global ch32uf2_recovery_system_reset_end
ch32uf2_recovery_system_reset:
    #if defined(CH32X03x)
        li a0, 0x4000
        .global x035_reset_to_flash
        .type x035_reset_to_flash,@function
    x035_reset_to_flash:
    #endif
    li t0, 0x40022000
    li t1, 0x45670123
    li t2, 0xcdef89ab
    sw t1, 0x04(t0)
    sw t2, 0x04(t0)
    sw t1, 0x28(t0)
    sw t2, 0x28(t0)
    #if defined(CH32X03x)
        sw a0, 0x0c(t0)
    #else
        li t1, 0x4000
        sw t1, 0x0c(t0)
    #endif
    fence iorw, iorw
    li t0, 0xe000e048
    li t1, 0xbeef0080
    sw t1, 0(t0)
1:
    j 1b
    .balign 4
ch32uf2_recovery_system_reset_end:

#endif
