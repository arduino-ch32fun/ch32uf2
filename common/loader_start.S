#include "common.h"

#if defined(CH32H417) || defined(CH32V467) || defined(CH32X315)

.section .init,"ax",@progbits
.global InterruptVector
InterruptVector:
    .option push
    .option norvc
    j .Lstart
    .option pop

    /* Absolute PFIC vector table. Only the selected USB IRQ is enabled. */
    #if defined(CH32H417) && CH32UF2_USB_HS
        .rept 55
        .word .Ltrap
        .endr
        .word USBHS_IRQHandler       /* USBHS, IRQ 56 */
    #elif defined(CH32H417)
        .rept 66
        .word .Ltrap
        .endr
        .word USBFS_IRQHandler       /* USBFS, IRQ 67 */
    #elif CH32UF2_V467_USB_PORT == 1
        .rept 82
        .word .Ltrap
        .endr
        .word USBHS_IRQHandler       /* USBHS1, IRQ 83 */
    #elif defined(CH32V467)
        .rept 84
        .word .Ltrap
        .endr
        .word USBHS_IRQHandler       /* USBHS2, IRQ 85 */
    #elif defined(CH32X315)
        .rept 54
        .word .Ltrap
        .endr
        .word USBHS_IRQHandler       /* USBHS, IRQ 55 */
    #endif

.Lstart:
    csrci mstatus, 8
    la t0, InterruptVector
    ori t0, t0, 3
    csrw mtvec, t0
    csrw 0x804, zero

    .option push
    .option norelax
    la gp, __global_pointer$
    .option pop
    la sp, _eusrstack
    andi sp, sp, -16
    la t0, _data_lma
    la t1, _data_vma
    la t2, _edata
.Lcopy:
    bgeu t1, t2, .Lclear_start
    lw t3, 0(t0)
    sw t3, 0(t1)
    addi t0, t0, 4
    addi t1, t1, 4
    j .Lcopy
.Lclear_start:
    la t1, _sbss
    la t2, _ebss
.Lclear:
    bgeu t1, t2, .Lmain
    sw zero, 0(t1)
    addi t1, t1, 4
    j .Lclear
.Lmain:
    fence.i
    call loader_main
    .balign 4
.Ltrap:
    j .Ltrap

#endif
