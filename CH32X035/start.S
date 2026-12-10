#include "../common/common.h"

#if defined(CH32X03x)

.equ USBFS_VECTOR, 45

.section .init,"ax",@progbits
.global InterruptVector
.type InterruptVector,@function
InterruptVector:
    csrci mstatus, 8
    csrw 0x804, zero     /* Use software register saves in the USB handler. */
    .option push
    .option norelax
    la gp, __global_pointer$
    .option pop
    la sp, _eusrstack

    la a0, _data_lma
    la a1, _data_vma
    la a2, _edata
1:
    lw a3, 0(a0)
    sw a3, 0(a1)
    addi a0, a0, 4
    addi a1, a1, 4
    bltu a1, a2, 1b

    la a0, _sbss
    la a1, _ebss
2:
    sw zero, 0(a0)
    addi a0, a0, 4
    bltu a0, a1, 2b

    /* Build the PFIC table in SRAM to keep 55 vector words out of flash. */
    la a0, _usb_vectors
    la a1, _usb_vectors_end
    la a2, .Lfault
    mv a3, a0
3:
    sw a2, 0(a3)
    addi a3, a3, 4
    bltu a3, a1, 3b
    la a2, USBFS_IRQHandler
    sw a2, USBFS_VECTOR * 4(a0)
    ori a0, a0, 3
    csrw mtvec, a0

    lui a0, 0xe000f
    li a1, 1             /* SysTick runs from HCLK/8 with its IRQ off. */
    sw a1, 0(a0)
    fence.i
    tail main
.balign 4
.Lfault:
    j .Lfault
.size InterruptVector, .-InterruptVector

.section .ramtext.x035_program,"ax",@progbits
.global x035_program
.type x035_program,@function
/* Erase, program and verify one 256-byte page while running from SRAM.
 * a0 is the physical CodeFlash address, a1 points to word-aligned SRAM data.
 * The USB interrupt already has machine interrupts masked.
 */
x035_program:
    lui a5, 0x40022
    li a3, 0x45670123
    li a4, 0xcdef89ab
    sw a3, 4(a5)
    sw a4, 4(a5)
    sw a3, 36(a5)
    sw a4, 36(a5)
    li a4, 0x34          /* Clear previous operation status. */
    sw a4, 12(a5)

    li a4, 0x20000       /* Fast page erase. */
    sw a4, 16(a5)
    sw a0, 20(a5)
    addi a4, a4, 0x40
    sw a4, 16(a5)
    jal t2, .Lflash_wait

    li a4, 0x90000       /* Reset the fast programming buffer. */
    sw a4, 16(a5)
    jal t2, .Lflash_wait

    mv a2, a0
    mv a3, a1
    addi a6, a0, 256
    lui t0, 0x10         /* Fast program. */
    lui t1, 0x50         /* Fast program and load one word. */
1:
    sw t0, 16(a5)
    lw a4, 0(a3)
    sw a4, 0(a2)
    sw t1, 16(a5)
    jal t2, .Lflash_wait
    addi a2, a2, 4
    addi a3, a3, 4
    bne a2, a6, 1b

    sw a0, 20(a5)
    addi t0, t0, 0x40    /* Commit the programming buffer. */
    sw t0, 16(a5)
    jal t2, .Lflash_wait
    li a4, 0x80
    sw a4, 16(a5)
    li a4, 0            /* Reset the result before checking flash. */
    lw a3, 12(a5)
    andi a3, a3, 0x10
    bnez a3, 3f
    fence.i
2:
    lw a2, 0(a0)
    lw a3, 0(a1)
    bne a2, a3, 3f
    addi a0, a0, 4
    addi a1, a1, 4
    bne a0, a6, 2b
    li a4, 1
3:
    mv a0, a4
    ret

.Lflash_wait:
    lw a4, 12(a5)
    andi a4, a4, 1
    bnez a4, .Lflash_wait
    jr t2
.size x035_program, .-x035_program

#endif
