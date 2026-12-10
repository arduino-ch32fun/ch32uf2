#include "../common/common.h"

#if CH32UF2_CH570_572

/* The CH570/CH572 boot window is mapped to address zero. */
.section .init,"ax",@progbits
.global _start
.global InterruptVector
.option norvc
_start:
InterruptVector:
    j reset_CH572
.option rvc
    /* USB_IRQn is vector 22. All earlier exceptions go to the fault handler. */
    .rept 21
    .word fault_CH572
    .endr
    .word USBFS_IRQHandler

.section .text.startup_CH572,"ax",@progbits
reset_CH572:
    .option push
    .option norelax
    la gp, __global_pointer$
    .option pop
    la sp, _eusrstack
    csrci mstatus, 8
    la t0, InterruptVector
    ori t0, t0, 3
    csrw mtvec, t0
    la a0, _highcode_lma
    la a1, _highcode_vma_start
    la a2, _highcode_vma_end
    call copy_words
    la a0, _data_lma
    la a1, _data_vma
    la a2, _edata
    call copy_words
    la a1, _sbss
    la a2, _ebss
1:
    bgeu a1, a2, 2f
    sw zero, 0(a1)
    addi a1, a1, 4
    j 1b
2:
    call main
.balign 4
fault_CH572:
    j fault_CH572

copy_words:
    bgeu a1, a2, 2f
1:
    lw a3, 0(a0)
    sw a3, 0(a1)
    addi a0, a0, 4
    addi a1, a1, 4
    bltu a1, a2, 1b
2:
    ret

/* Copied to CodeFlash address zero while an upload is in progress. The
 * manual-boot ROM configuration write must execute from SRAM.
 */
.section .rodata.ch32uf2_recovery_ch572,"a",@progbits
.balign 4
.global ch32uf2_recovery_ch572
.global ch32uf2_recovery_ch572_end
ch32uf2_recovery_ch572:
    .option push
    .option norelax
    la t0, 2f
    la t1, ch32uf2_recovery_ch572_end
    lui t2, 0x20000
    mv t3, t2
1:
    lw t4, 0(t0)
    sw t4, 0(t2)
    addi t0, t0, 4
    addi t2, t2, 4
    bltu t0, t1, 1b
    fence.i
    jr t3
    .balign 4
2:
    li t0, 0x40001040
    li t1, 0x57
    sb t1, 0(t0)
    li t1, 0xa8
    sb t1, 0(t0)
    nop
    nop
    lbu t1, 4(t0)
    andi t1, t1, ~0x40
    ori t1, t1, 0x80
    sb t1, 4(t0)
    li t1, 0x80
    sb t1, 3(t0)
    li t1, 5
    sb t1, 6(t0)
3:
    j 3b
    .option pop
    .balign 4
ch32uf2_recovery_ch572_end:

#endif
