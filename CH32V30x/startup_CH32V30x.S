#include "../common/common.h"

#if defined(CH32V30x)

;/********************************** (C) COPYRIGHT *******************************
;* File Name          : startup_CH32V30x.S
;* Author             : WCH
;* Version            : V1.0.1
;* Date               : 2024/01/31
;* Description        : CH32V303/305/307/317
;*                    vector table for eclipse toolchain.
;*********************************************************************************
;* Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
;* Attention: This software (modified or not) and binary are used for
;* microcontroller manufactured by Nanjing Qinheng Microelectronics.
*******************************************************************************/

/*
 * CH32UF2 system-region startup.
 *
 * Adapted from the local WCH V20x startup; vectors follow ch32fun V30x IRQ numbers. The local
 * copy lets the bootloader provide its own system-region entry without
 * relying on an installed startup file.
 *
 * Intentional differences from the WCH startup:
 *
 * 1. The loader Makefile selects this local startup file.
 *
 * 2. handle_reset copies .highcode_init and .highcode into RAM before .data,
 *    .bss, constructors, SystemInit, or main can run.
 *    Reason: flash erase/program helpers are linked into those sections and
 *    must execute from RAM while the flash controller is busy writing flash.
 *
 * 3. handle_reset enters main with "jr t0" instead of WCH's
 *    "csrw mepc, t0" + "mret" sequence.
 *    Reason: CH32UF2 needs to remain in machine mode until it hands control to
 *    the app. Dropping through mret here leaves later boot/app handoff code
 *    unable to perform the privileged CSR setup expected by the startup path.
 *
 * 4. _start jumps to handle_reset through an absolute linked address instead
 *    of a PC-relative branch.
 *    Reason: BOOT0 maps the hidden system region to 0x00000000 while it is
 *    held. A PC-relative branch continues through that zero alias, which makes
 *    startup's linker-generated copy addresses point at 0x00008000 instead of
 *    RAM and faults before CH32UF2 can print or initialize USB. The absolute
 *    jump immediately normalizes execution back to the real 0x1FFFxxxx system
 *    region address.
 */

    .section    .init,"ax",@progbits
    .global _start
    .align  1
_start:
    .option push
    .option norelax
    lui t0, %hi(handle_reset)
    addi    t0, t0, %lo(handle_reset)
    jr  t0
    .option pop

    .section    .vector,"ax",@progbits
    .align  1
_vector_base:
    .option norvc;
    .word _start
    .word 0
    .word NMI_Handler
    .word HardFault_Handler
    .word 0
    .word Ecall_M_Mode_Handler
    .word 0
    .word 0
    .word Ecall_U_Mode_Handler
    .word Break_Point_Handler
    .word 0
    .word 0
    .word SysTick_Handler
    .word 0
    .word SW_Handler
    .word 0
    .word WWDG_IRQHandler
    .word PVD_IRQHandler
    .word TAMPER_IRQHandler
    .word RTC_IRQHandler
    .word FLASH_IRQHandler
    .word RCC_IRQHandler
    .word EXTI0_IRQHandler
    .word EXTI1_IRQHandler
    .word EXTI2_IRQHandler
    .word EXTI3_IRQHandler
    .word EXTI4_IRQHandler
    .word DMA1_Channel1_IRQHandler
    .word DMA1_Channel2_IRQHandler
    .word DMA1_Channel3_IRQHandler
    .word DMA1_Channel4_IRQHandler
    .word DMA1_Channel5_IRQHandler
    .word DMA1_Channel6_IRQHandler
    .word DMA1_Channel7_IRQHandler
    .word ADC_IRQHandler
    .word USB_HP_CAN1_TX_IRQHandler
    .word USB_LP_CAN1_RX0_IRQHandler
    .word CAN1_RX1_IRQHandler
    .word CAN1_SCE_IRQHandler
    .word EXTI9_5_IRQHandler
    .word TIM1_BRK_IRQHandler
    .word TIM1_UP_IRQHandler
    .word TIM1_TRG_COM_IRQHandler
    .word TIM1_CC_IRQHandler
    .word TIM2_IRQHandler
    .word TIM3_IRQHandler
    .word TIM4_IRQHandler
    .word I2C1_EV_IRQHandler
    .word I2C1_ER_IRQHandler
    .word I2C2_EV_IRQHandler
    .word I2C2_ER_IRQHandler
    .word SPI1_IRQHandler
    .word SPI2_IRQHandler
    .word USART1_IRQHandler
    .word USART2_IRQHandler
    .word USART3_IRQHandler
    .word EXTI15_10_IRQHandler
    .word RTCAlarm_IRQHandler
#if defined(CH32V30x_D8C)
    .word USBWakeUp_IRQHandler
#else
    .word 0
#endif
    .word TIM8_BRK_IRQHandler
    .word TIM8_UP_IRQHandler
    .word TIM8_TRG_COM_IRQHandler
    .word TIM8_CC_IRQHandler
    .word RNG_IRQHandler
    .word FSMC_IRQHandler
    .word SDIO_IRQHandler
    .word TIM5_IRQHandler
    .word SPI3_IRQHandler
    .word UART4_IRQHandler
    .word UART5_IRQHandler
    .word TIM6_IRQHandler
    .word TIM7_IRQHandler
    .word DMA2_Channel1_IRQHandler
    .word DMA2_Channel2_IRQHandler
    .word DMA2_Channel3_IRQHandler
    .word DMA2_Channel4_IRQHandler
    .word DMA2_Channel5_IRQHandler
#if defined(CH32V30x_D8C)
    .word ETH_IRQHandler
#else
    .word 0
#endif
    .word 0
    .word 0
    .word 0
    .word 0
    .word 0
    .word USBFS_IRQHandler
#if defined(CH32V30x_D8C)
    .word USBHSWakeUp_IRQHandler
#else
    .word 0
#endif
#if defined(CH32V30x_D8C)
    .word USBHS_IRQHandler
#else
    .word 0
#endif
#if defined(CH32V30x_D8C)
    .word DVP_IRQHandler
#else
    .word 0
#endif
    .word UART6_IRQHandler
    .word UART7_IRQHandler
    .word UART8_IRQHandler
    .word TIM9_BRK_IRQHandler
    .word TIM9_UP_IRQHandler
    .word TIM9_TRG_COM_IRQHandler
    .word TIM9_CC_IRQHandler
    .word TIM10_BRK_IRQHandler
    .word TIM10_UP_IRQHandler
    .word TIM10_TRG_COM_IRQHandler
    .word TIM10_CC_IRQHandler
    .word DMA2_Channel6_IRQHandler
    .word DMA2_Channel7_IRQHandler
    .word DMA2_Channel8_IRQHandler
    .word DMA2_Channel9_IRQHandler
    .word DMA2_Channel10_IRQHandler
    .word DMA2_Channel11_IRQHandler
    .option rvc;
    .section    .text.vector_handler, "ax", @progbits
    .weak NMI_Handler
    .weak HardFault_Handler
    .weak Ecall_M_Mode_Handler
    .weak Ecall_U_Mode_Handler
    .weak Break_Point_Handler
    .weak SysTick_Handler
    .weak SW_Handler
    .weak WWDG_IRQHandler
    .weak PVD_IRQHandler
    .weak TAMPER_IRQHandler
    .weak RTC_IRQHandler
    .weak FLASH_IRQHandler
    .weak RCC_IRQHandler
    .weak EXTI0_IRQHandler
    .weak EXTI1_IRQHandler
    .weak EXTI2_IRQHandler
    .weak EXTI3_IRQHandler
    .weak EXTI4_IRQHandler
    .weak DMA1_Channel1_IRQHandler
    .weak DMA1_Channel2_IRQHandler
    .weak DMA1_Channel3_IRQHandler
    .weak DMA1_Channel4_IRQHandler
    .weak DMA1_Channel5_IRQHandler
    .weak DMA1_Channel6_IRQHandler
    .weak DMA1_Channel7_IRQHandler
    .weak ADC_IRQHandler
    .weak USB_HP_CAN1_TX_IRQHandler
    .weak USB_LP_CAN1_RX0_IRQHandler
    .weak CAN1_RX1_IRQHandler
    .weak CAN1_SCE_IRQHandler
    .weak EXTI9_5_IRQHandler
    .weak TIM1_BRK_IRQHandler
    .weak TIM1_UP_IRQHandler
    .weak TIM1_TRG_COM_IRQHandler
    .weak TIM1_CC_IRQHandler
    .weak TIM2_IRQHandler
    .weak TIM3_IRQHandler
    .weak TIM4_IRQHandler
    .weak I2C1_EV_IRQHandler
    .weak I2C1_ER_IRQHandler
    .weak I2C2_EV_IRQHandler
    .weak I2C2_ER_IRQHandler
    .weak SPI1_IRQHandler
    .weak SPI2_IRQHandler
    .weak USART1_IRQHandler
    .weak USART2_IRQHandler
    .weak USART3_IRQHandler
    .weak EXTI15_10_IRQHandler
    .weak RTCAlarm_IRQHandler
    .weak USBWakeUp_IRQHandler
    .weak TIM8_BRK_IRQHandler
    .weak TIM8_UP_IRQHandler
    .weak TIM8_TRG_COM_IRQHandler
    .weak TIM8_CC_IRQHandler
    .weak RNG_IRQHandler
    .weak FSMC_IRQHandler
    .weak SDIO_IRQHandler
    .weak TIM5_IRQHandler
    .weak SPI3_IRQHandler
    .weak UART4_IRQHandler
    .weak UART5_IRQHandler
    .weak TIM6_IRQHandler
    .weak TIM7_IRQHandler
    .weak DMA2_Channel1_IRQHandler
    .weak DMA2_Channel2_IRQHandler
    .weak DMA2_Channel3_IRQHandler
    .weak DMA2_Channel4_IRQHandler
    .weak DMA2_Channel5_IRQHandler
    .weak ETH_IRQHandler
    .weak USBFS_IRQHandler
    .weak USBHSWakeUp_IRQHandler
    .weak USBHS_IRQHandler
    .weak DVP_IRQHandler
    .weak UART6_IRQHandler
    .weak UART7_IRQHandler
    .weak UART8_IRQHandler
    .weak TIM9_BRK_IRQHandler
    .weak TIM9_UP_IRQHandler
    .weak TIM9_TRG_COM_IRQHandler
    .weak TIM9_CC_IRQHandler
    .weak TIM10_BRK_IRQHandler
    .weak TIM10_UP_IRQHandler
    .weak TIM10_TRG_COM_IRQHandler
    .weak TIM10_CC_IRQHandler
    .weak DMA2_Channel6_IRQHandler
    .weak DMA2_Channel7_IRQHandler
    .weak DMA2_Channel8_IRQHandler
    .weak DMA2_Channel9_IRQHandler
    .weak DMA2_Channel10_IRQHandler
    .weak DMA2_Channel11_IRQHandler
NMI_Handler:
HardFault_Handler:
Ecall_M_Mode_Handler:
Ecall_U_Mode_Handler:
Break_Point_Handler:
SysTick_Handler:
SW_Handler:
WWDG_IRQHandler:
PVD_IRQHandler:
TAMPER_IRQHandler:
RTC_IRQHandler:
FLASH_IRQHandler:
RCC_IRQHandler:
EXTI0_IRQHandler:
EXTI1_IRQHandler:
EXTI2_IRQHandler:
EXTI3_IRQHandler:
EXTI4_IRQHandler:
DMA1_Channel1_IRQHandler:
DMA1_Channel2_IRQHandler:
DMA1_Channel3_IRQHandler:
DMA1_Channel4_IRQHandler:
DMA1_Channel5_IRQHandler:
DMA1_Channel6_IRQHandler:
DMA1_Channel7_IRQHandler:
ADC_IRQHandler:
USB_HP_CAN1_TX_IRQHandler:
USB_LP_CAN1_RX0_IRQHandler:
CAN1_RX1_IRQHandler:
CAN1_SCE_IRQHandler:
EXTI9_5_IRQHandler:
TIM1_BRK_IRQHandler:
TIM1_UP_IRQHandler:
TIM1_TRG_COM_IRQHandler:
TIM1_CC_IRQHandler:
TIM2_IRQHandler:
TIM3_IRQHandler:
TIM4_IRQHandler:
I2C1_EV_IRQHandler:
I2C1_ER_IRQHandler:
I2C2_EV_IRQHandler:
I2C2_ER_IRQHandler:
SPI1_IRQHandler:
SPI2_IRQHandler:
USART1_IRQHandler:
USART2_IRQHandler:
USART3_IRQHandler:
EXTI15_10_IRQHandler:
RTCAlarm_IRQHandler:
USBWakeUp_IRQHandler:
TIM8_BRK_IRQHandler:
TIM8_UP_IRQHandler:
TIM8_TRG_COM_IRQHandler:
TIM8_CC_IRQHandler:
RNG_IRQHandler:
FSMC_IRQHandler:
SDIO_IRQHandler:
TIM5_IRQHandler:
SPI3_IRQHandler:
UART4_IRQHandler:
UART5_IRQHandler:
TIM6_IRQHandler:
TIM7_IRQHandler:
DMA2_Channel1_IRQHandler:
DMA2_Channel2_IRQHandler:
DMA2_Channel3_IRQHandler:
DMA2_Channel4_IRQHandler:
DMA2_Channel5_IRQHandler:
ETH_IRQHandler:
USBFS_IRQHandler:
USBHSWakeUp_IRQHandler:
USBHS_IRQHandler:
DVP_IRQHandler:
UART6_IRQHandler:
UART7_IRQHandler:
UART8_IRQHandler:
TIM9_BRK_IRQHandler:
TIM9_UP_IRQHandler:
TIM9_TRG_COM_IRQHandler:
TIM9_CC_IRQHandler:
TIM10_BRK_IRQHandler:
TIM10_UP_IRQHandler:
TIM10_TRG_COM_IRQHandler:
TIM10_CC_IRQHandler:
DMA2_Channel6_IRQHandler:
DMA2_Channel7_IRQHandler:
DMA2_Channel8_IRQHandler:
DMA2_Channel9_IRQHandler:
DMA2_Channel10_IRQHandler:
DMA2_Channel11_IRQHandler:
1:
    j 1b

    .section    .text.handle_reset,"ax",@progbits
    .weak   handle_reset
    .align  1
handle_reset:
.option push
.option norelax
    la  gp, __global_pointer$
.option pop
1:
    la  sp, _eusrstack
2:
/* CH32UF2 change: copy RAM-executed flash helpers before any C/C++ can call them. */
    la  a0, _highcode_init_lma
    la  a1, _highcode_init_vma_start
    la  a2, _highcode_init_vma_end
    bgeu    a1, a2, 2f
1:
    lw  t0, (a0)
    sw  t0, (a1)
    addi    a0, a0, 4
    addi    a1, a1, 4
    bltu    a1, a2, 1b
2:
    la  a0, _highcode_lma
    la  a1, _highcode_vma_start
    la  a2, _highcode_vma_end
    bgeu    a1, a2, 2f
1:
    lw  t0, (a0)
    sw  t0, (a1)
    addi    a0, a0, 4
    addi    a1, a1, 4
    bltu    a1, a2, 1b
2:
/* Load data section from flash to RAM */
    la  a0, _data_lma
    la  a1, _data_vma
    la  a2, _edata
    bgeu    a1, a2, 2f
1:
    lw  t0, (a0)
    sw  t0, (a1)
    addi    a0, a0, 4
    addi    a1, a1, 4
    bltu    a1, a2, 1b
2:
/* Clear bss section */
    la  a0, _sbss
    la  a1, _ebss
    bgeu    a0, a1, 2f
1:
    sw  zero, (a0)
    addi    a0, a0, 4
    bltu    a0, a1, 1b
2:
#if defined(__PIO_BUILD_FREERTOS__) || defined(__PIO_BUILD_HARMONY_LITEOS__) || defined(__PIO_BUILD_RT_THREAD__) || defined(__PIO_BUILD_TENCENT_OS__)
/* Enable interrupt */
    li  t0, 0x1800
    csrw    mstatus, t0
#else
/* Enable interrupt */
    li  t0, 0x88
    csrw    mstatus, t0
#endif

/* Configure the interrupt vector table recognition mode and entry address mode */
    la  t0, _vector_base
    ori t0, t0, 3
    csrw    mtvec, t0

#if defined(__PIO_CPP_SUPPORT__)
/* register fini (destructor array) call at exit if wanted (bloats up RAM+Flash) */
#if defined(__PIO_CPP_CALL_FINI__)
    la  a0,__libc_fini_array
    call    atexit
#endif
/* call into C++ constructors now */
    call    __libc_init_array
#endif

    call board_clock_reset
    call SystemInit
#if defined(__PIO_BUILD_RT_THREAD__)
/* RT-Thread has special entry point, it will call our main() later */
    la  t0, entry
#else
    la  t0, main
#endif
/* CH32UF2 change: keep machine mode instead of entering main through mret. */
    jr  t0

#endif
