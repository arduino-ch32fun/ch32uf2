#include "../common/common.h"

#if defined(CH32V467)

#include "../ch32fun/ch32uf2_timing.h"

.section .uf2_entry,"ax",@progbits
.global v467_uf2_entry
v467_uf2_entry:
    .option push
    .option norvc
    /* The reset alias is zero in system boot mode. Use the physical
     * address for startup code and data references. */
    /* Match V20x/V30x: retain entry state in BKP_DATAR10. */
    li t0, 0x4002101c
    lw t1, 0(t0)
    li t2, 0x18000000
    or t1, t1, t2
    sw t1, 0(t0)
    li t0, 0x40007000
    lw t1, 0(t0)
    ori t1, t1, 0x100
    sw t1, 0(t0)
    li t0, 0x40006c28
    lhu t1, 0(t0)
    sh zero, 0(t0)
    li t2, 0xf016
    beq t1, t2, loader
    li t2, 0xf017
    bne t1, t2, 1f
    li t2, 0x40021024
    lw t3, 0(t2)
    li t2, 0x08000000
    and t2, t3, t2
    bnez t2, 1f
    li t2, 0x14000000
    and t2, t3, t2
    bnez t2, loader
1:
    li t2, 0x40021024
    lw t3, 0(t2)
    li t1, 0x01000000
    or t3, t3, t1
    sw t3, 0(t2)
    li t4, 0x08000000
    lw t1, 0(t4)
    andi t1, t1, 0x7f
    li t2, 0x6f
    bne t1, t2, loader

    li t1, 0xf017
    sh t1, 0(t0)
    fence iorw, iorw

    /* The reset clock is 20 MHz HSI. Count HCLK with IRQs disabled. */
    li t3, 0xe000f000
    sw zero, 0(t3)
    sw zero, 8(t3)
    sw zero, 12(t3)
    li t1, 5
    sw t1, 0(t3)
    li t2, CH32UF2_V467_TAP_TICKS
3:
    lw t1, 8(t3)
    bltu t1, t2, 3b
    sw zero, 0(t3)
    sw zero, 8(t3)
    sw zero, 12(t3)
    sh zero, 0(t0)
    fence iorw, iorw
    jr t4

loader:
    lui t0, %hi(InterruptVector)
    addi t0, t0, %lo(InterruptVector)
    jr t0
    .option pop

#endif
