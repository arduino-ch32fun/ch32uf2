#include "../common/common.h"
#include "../ch32fun/ch32uf2_timing.h"

#if CH32UF2_CH5XX_LOADER

/* The CH5xx boot window can be mapped to address zero. */
.section .init,"ax",@progbits
.global _start
.global InterruptVector
.option norvc
_start:
InterruptVector:
#if CH32UF2_CH5XX_PHYSICAL_BOOT
    j boot_physical
#else
    j reset_CH5xx
#endif
.option rvc
    /* CH571/CH573 use instructions in their vectors. The other targets use pointers. */
#if CH32UF2_CH571_573
    .option norvc
    .rept 21
    j fault_CH5xx
    .endr
    j USBFS_IRQHandler
    .option rvc
#else
    .rept 21
    .word fault_CH5xx
    .endr
    #if CH32UF2_USB_HS
        .rept 15
        .word fault_CH5xx
        .endr
        .word USBHS_IRQHandler
    #else
        .word USBFS_IRQHandler
    #endif
#endif

.section .text.startup_CH5xx,"ax",@progbits
#if CH32UF2_CH5XX_PHYSICAL_BOOT
    /* Hardware may first fetch from the boot alias at zero. Run the rest of the
    * loader from the physical address so the application can use the same entry. */
    boot_physical:
        lui t0, %hi(reset_CH5xx)
        jr %lo(reset_CH5xx)(t0)
#endif

reset_CH5xx:
    .option push
    .option norelax
    la gp, __global_pointer$
    .option pop
    la sp, _eusrstack
    csrci mstatus, 8
    csrw 0x804, zero
#if CH32UF2_CH584_585
    li t0, 0x1f
    csrw 0xbc0, t0
#endif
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
    /* RAM and vectors are ready. Drivers enable their own peripheral IRQs. */
    csrsi mstatus, 8
    call main
.balign 4
fault_CH5xx:
    j fault_CH5xx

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
.section .rodata.ch32uf2_recovery_ch5xx,"a",@progbits
.balign 4
.global ch32uf2_recovery_ch5xx
.global ch32uf2_recovery_ch5xx_end
ch32uf2_recovery_ch5xx:
#if CH32UF2_CH5XX_PHYSICAL_BOOT
    csrci mstatus, 8
    li t0, 0x40001047
    li t1, CH32UF2_CH5XX_ENTRY_REQUEST
    sb t1, 0(t0)
    lui t0, 0x78
    jr t0
#else
    .option push
    .option norelax
    la t0, 2f
    la t1, ch32uf2_recovery_ch5xx_end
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
#endif
    .balign 4
ch32uf2_recovery_ch5xx_end:

#endif
