#include "../common/common.h"

#if defined(CH32V10x)

.section .init,"ax",@progbits
.global InterruptVector
.type InterruptVector,@function
InterruptVector:
    /* Use absolute RAM addresses here. BOOT0 maps system flash at zero.
       With BOOT0 low, the application or recovery stub runs a RAM copy.
       The rest of the image is PC-relative or gp-relative. */
    /* Round down to keep the stack address in a single instruction. */
    lui sp, ((0x20000000 + CH32UF2_RAM_SIZE) >> 12)
    c.addi16sp sp, -16
    /* Clear the application request on parts with a full-size SRAM layout. */
    c.swsp zero, 8(sp)
    c.swsp zero, 12(sp)
    lui gp, %hi(__global_pointer$)
    addi gp, gp, %lo(__global_pointer$)
    lui a0, %hi(_sbss)
    addi a0, a0, %lo(_sbss)
    /* The low bits encode a signed offset from gp, not an address. */
    .option push
    .option norelax
    addi a1, gp, %lo(_ebss_gp)
    .option pop
1:
    sw zero, 0(a0)
    addi a0, a0, 4
    bltu a0, a1, 1b
    tail main
.size InterruptVector, .-InterruptVector

.section .text.v103_program,"ax",@progbits
.global v103_program
v103_program:
    add a2, a0, a2
    mv t0, a0
    mv t1, a1
    lui a5, 0x40022
    li a4, 1
    sw a4, 16(a5)       /* Program halfwords. */
1:
    lhu a4, 0(a1)
    sh a4, 0(a0)
2:
    lw a4, 12(a5)
    andi a4, a4, 1
    bnez a4, 2b
    addi a0, a0, 2
    addi a1, a1, 2
    bne a0, a2, 1b
    sw zero, 16(a5)     /* Leave programming mode before verifying. */
    fence.i
    mv a0, t0
    mv a1, t1
3:
    lw a3, 0(a0)
    lw a4, 0(a1)
    bne a3, a4, 4f
    addi a0, a0, 4
    addi a1, a1, 4
    bne a0, a2, 3b
    li a0, 1
    ret
4:
    li a0, 0
    ret

/* V103 cannot fetch instructions from physical system flash with BOOT0 low.
 * Copy the complete 2 KiB image to the same address used by the core.
 */
.section .rodata.v103_recovery,"a",@progbits
.balign 4
.global v103_recovery
.global v103_recovery_end
v103_recovery:
    lui a0, 0x1ffff
    lui a1, 0x20001
    li a2, 512
1:
    c.lw a3, 0(a0)
    c.sw a3, 0(a1)
    c.addi a0, 4
    c.addi a1, 4
    c.addi a2, -1
    c.bnez a2, 1b
    fence.i
    lui a1, 0x20001
    c.jr a1
    .balign 4
v103_recovery_end:
.global v103_recovery_size
.set v103_recovery_size, v103_recovery_end - v103_recovery

#endif
