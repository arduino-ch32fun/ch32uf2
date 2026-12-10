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
    /* The alternate flash/RAM option maps only 136 KiB of SRAM. */
    li t0, 0x4002201c
    lw t1, 0(t0)
    andi t1, t1, CH32UF2_V467_SMALL_RAM_OPTION
    li t0, CH32UF2_V467_REQUEST_ADDRESS
    beqz t1, 4f
    li t0, CH32UF2_V467_SMALL_RAM_REQUEST_ADDRESS
4:
    lw t1, 0(t0)
    lw t2, 4(t0)
    sw zero, 0(t0)
    sw zero, 4(t0)
    li t3, 0x32465554
    bne t1, t3, 1f
    not t3, t3
    beq t2, t3, loader
1:
    li t3, 0x44544632
    bne t1, t3, 2f
    not t3, t3
    beq t2, t3, loader
2:
    li t4, 0x08000000
    lw t1, 0(t4)
    andi t1, t1, 0x7f
    li t2, 0x6f
    bne t1, t2, loader

    li t1, 0x44544632
    sw t1, 0(t0)
    not t1, t1
    sw t1, 4(t0)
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
    sw zero, 0(t0)
    sw zero, 4(t0)
    fence iorw, iorw
    jr t4

loader:
    lui t0, %hi(InterruptVector)
    addi t0, t0, %lo(InterruptVector)
    jr t0
    .option pop

#endif
