#include "../common/common.h"

#if defined(CH32H417)

#include "../ch32fun/ch32uf2_timing.h"

/* Runs before either core initializes RAM. CH32UF2 uses the system bootloader
 * region and leaves application flash starting at zero. The last eight bytes
 * of shared SRAM hold the reset request.
 */
.section .uf2_entry,"ax",@progbits
.global h417_uf2_entry
h417_uf2_entry:
    .option push
    .option norvc
    li t0, 0x2017fff8
    lw t1, 0(t0)
    lw t2, 4(t0)
    sw zero, 0(t0)
    sw zero, 4(t0)
    li t3, 0x32465554
    bne t1, t3, 3f
    not t3, t3
    beq t2, t3, 2f
3:
    /* A second reset inside the window enters the loader. A distinct magic
     * keeps an application-requested reset independent of double tapping.
     * The request is consumed before C startup uses the application stack. */
    li t3, 0x44544632
    bne t1, t3, 1f
    not t3, t3
    beq t2, t3, 2f
1:
    li t0, 0x08000000
    lw t1, 0(t0)
    andi t1, t1, 0x7f
    li t2, 0x6f
    bne t1, t2, 2f
    /* Reset starts on V3F at 25 MHz HSI. Start SysTick without interrupts;
     * mcycle is not enabled at this point in the reset sequence. */
    li t3, 0x2017fff8
    li t1, 0x44544632
    sw t1, 0(t3)
    not t1, t1
    sw t1, 4(t3)
    fence iorw, iorw
    li t5, 0xe000f000
    sw zero, 0(t5)
    sw zero, 8(t5)
    sw zero, 12(t5)
    li t1, 5
    sw t1, 0(t5)
    li t2, CH32UF2_H417_TAP_TICKS
4:
    lw t4, 8(t5)
    bltu t4, t2, 4b
    sw zero, 0(t5)
    sw zero, 8(t5)
    sw zero, 12(t5)
    sw zero, 0(t3)
    sw zero, 4(t3)
    fence iorw, iorw
    /* The remap reset must not carry PINRSTF into the application's reset
     * detector, which would mistake this handoff for a second tap. */
    li t0, 0x40021028
    lw t1, 0(t0)
    li t2, 0x01000000
    or t1, t1, t2
    sw t1, 0(t0)
    /* Switch the zero alias to application flash with a system reset. The
     * application is linked at zero, so a direct jump is insufficient. */
    li t0, 0x40022000
    li t1, 0x45670123
    sw t1, 0x04(t0)
    li t2, 0xcdef89ab
    sw t2, 0x04(t0)
    sw t1, 0x28(t0)
    sw t2, 0x28(t0)
    lw t1, 0x0c(t0)
    li t2, ~0x4030
    and t1, t1, t2
    sw t1, 0x0c(t0)
    li t0, 0xe000e048
    li t1, 0xbeef0080
    sw t1, 0(t0)
5:  j 5b
2:
    tail InterruptVector
    .option pop

#endif
