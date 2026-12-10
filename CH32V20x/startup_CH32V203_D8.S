#include "../common/common.h"

#if defined(CH32V20x_D8) || defined(CH32V20x_D8W)

;/********************************** (C) COPYRIGHT *******************************
;* File Name          : startup_CH32V203_D8.S
;* Author             : WCH
;* Version            : V1.0.1
;* Date               : 2024/01/31
;* Description        : CH32V203RB
;*                    vector table for eclipse toolchain.
;*********************************************************************************
;* Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
;* Attention: This software (modified or not) and binary are used for
;* microcontroller manufactured by Nanjing Qinheng Microelectronics.
*******************************************************************************/

/*
 * CH32UF2 system-region startup.
 *
 * This is a project-local copy of WCH's CH32V20x D8 startup file. The local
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
    .word   _start
    .word   0
    .word   NMI_Handler                /* NMI */
    .word   HardFault_Handler          /* Hard Fault */
    .word   0
    .word   Ecall_M_Mode_Handler       /* Ecall M Mode */
    .word   0
    .word   0
    .word   Ecall_U_Mode_Handler       /* Ecall U Mode */
    .word   Break_Point_Handler        /* Break Point */
    .word   0
    .word   0
    .word   SysTick_Handler            /* SysTick */
    .word   0
    .word   SW_Handler                 /* SW */
    .word   0
    /* External Interrupts */
    .word   WWDG_IRQHandler            /* Window Watchdog */
    .word   PVD_IRQHandler             /* PVD through EXTI Line detect */
    .word   TAMPER_IRQHandler          /* TAMPER */
    .word   RTC_IRQHandler             /* RTC */
    .word   FLASH_IRQHandler           /* Flash */
    .word   RCC_IRQHandler             /* RCC */
    .word   EXTI0_IRQHandler           /* EXTI Line 0 */
    .word   EXTI1_IRQHandler           /* EXTI Line 1 */
    .word   EXTI2_IRQHandler           /* EXTI Line 2 */
    .word   EXTI3_IRQHandler           /* EXTI Line 3 */
    .word   EXTI4_IRQHandler           /* EXTI Line 4 */
    .word   DMA1_Channel1_IRQHandler   /* DMA1 Channel 1 */
    .word   DMA1_Channel2_IRQHandler   /* DMA1 Channel 2 */
    .word   DMA1_Channel3_IRQHandler   /* DMA1 Channel 3 */
    .word   DMA1_Channel4_IRQHandler   /* DMA1 Channel 4 */
    .word   DMA1_Channel5_IRQHandler   /* DMA1 Channel 5 */
    .word   DMA1_Channel6_IRQHandler   /* DMA1 Channel 6 */
    .word   DMA1_Channel7_IRQHandler   /* DMA1 Channel 7 */
    .word   ADC1_2_IRQHandler          /* ADC1_2 */
    .word   USB_HP_CAN1_TX_IRQHandler  /* USB HP and CAN1 TX */
    .word   USB_LP_CAN1_RX0_IRQHandler /* USB LP and CAN1RX0 */
    .word   CAN1_RX1_IRQHandler        /* CAN1 RX1 */
    .word   CAN1_SCE_IRQHandler        /* CAN1 SCE */
    .word   EXTI9_5_IRQHandler         /* EXTI Line 9..5 */
    .word   TIM1_BRK_IRQHandler        /* TIM1 Break */
    .word   TIM1_UP_IRQHandler         /* TIM1 Update */
    .word   TIM1_TRG_COM_IRQHandler    /* TIM1 Trigger and Commutation */
    .word   TIM1_CC_IRQHandler         /* TIM1 Capture Compare */
    .word   TIM2_IRQHandler            /* TIM2 */
    .word   TIM3_IRQHandler            /* TIM3 */
    .word   TIM4_IRQHandler            /* TIM4 */
    .word   I2C1_EV_IRQHandler         /* I2C1 Event */
    .word   I2C1_ER_IRQHandler         /* I2C1 Error */
    .word   I2C2_EV_IRQHandler         /* I2C2 Event */
    .word   I2C2_ER_IRQHandler         /* I2C2 Error */
    .word   SPI1_IRQHandler            /* SPI1 */
    .word   SPI2_IRQHandler            /* SPI2 */
    .word   USART1_IRQHandler          /* USART1 */
    .word   USART2_IRQHandler          /* USART2 */
    .word   USART3_IRQHandler          /* USART3 */
    .word   EXTI15_10_IRQHandler       /* EXTI Line 15..10 */
    .word   RTCAlarm_IRQHandler        /* RTC Alarm through EXTI Line */
    .word   USBWakeUp_IRQHandler       /* USB Wake up from suspend */
    .word   USBFS_IRQHandler           /* USBFS Break */
    .word   USBFSWakeUp_IRQHandler     /* USBFS Wake up from suspend */
    .word   ETH_IRQHandler             /* ETH global */
    .word   ETHWakeUp_IRQHandler       /* ETH Wake up */
    .word   0                          /* BLE BB */
    .word   0                          /* BLE LLE */
    .word   TIM5_IRQHandler            /* TIM5 */
    .word   UART4_IRQHandler           /* UART4 */
    .word   DMA1_Channel8_IRQHandler   /* DMA1 Channel8 */
    .word   OSC32KCal_IRQHandler       /* OSC32KCal */
    .word   OSCWakeUp_IRQHandler       /* OSC Wake Up */

    .option rvc;
    .section    .text.vector_handler, "ax", @progbits
    .weak   NMI_Handler                /* NMI */
    .weak   HardFault_Handler          /* Hard Fault */
    .weak   Ecall_M_Mode_Handler       /* Ecall M Mode */
    .weak   Ecall_U_Mode_Handler       /* Ecall U Mode */
    .weak   Break_Point_Handler        /* Break Point */
    .weak   SysTick_Handler            /* SysTick */
    .weak   SW_Handler                 /* SW */
    .weak   WWDG_IRQHandler            /* Window Watchdog */
    .weak   PVD_IRQHandler             /* PVD through EXTI Line detect */
    .weak   TAMPER_IRQHandler          /* TAMPER */
    .weak   RTC_IRQHandler             /* RTC */
    .weak   FLASH_IRQHandler           /* Flash */
    .weak   RCC_IRQHandler             /* RCC */
    .weak   EXTI0_IRQHandler           /* EXTI Line 0 */
    .weak   EXTI1_IRQHandler           /* EXTI Line 1 */
    .weak   EXTI2_IRQHandler           /* EXTI Line 2 */
    .weak   EXTI3_IRQHandler           /* EXTI Line 3 */
    .weak   EXTI4_IRQHandler           /* EXTI Line 4 */
    .weak   DMA1_Channel1_IRQHandler   /* DMA1 Channel 1 */
    .weak   DMA1_Channel2_IRQHandler   /* DMA1 Channel 2 */
    .weak   DMA1_Channel3_IRQHandler   /* DMA1 Channel 3 */
    .weak   DMA1_Channel4_IRQHandler   /* DMA1 Channel 4 */
    .weak   DMA1_Channel5_IRQHandler   /* DMA1 Channel 5 */
    .weak   DMA1_Channel6_IRQHandler   /* DMA1 Channel 6 */
    .weak   DMA1_Channel7_IRQHandler   /* DMA1 Channel 7 */
    .weak   ADC1_2_IRQHandler          /* ADC1_2 */
    .weak   USB_HP_CAN1_TX_IRQHandler  /* USB HP and CAN1 TX */
    .weak   USB_LP_CAN1_RX0_IRQHandler /* USB LP and CAN1RX0 */
    .weak   CAN1_RX1_IRQHandler        /* CAN1 RX1 */
    .weak   CAN1_SCE_IRQHandler        /* CAN1 SCE */
    .weak   EXTI9_5_IRQHandler         /* EXTI Line 9..5 */
    .weak   TIM1_BRK_IRQHandler        /* TIM1 Break */
    .weak   TIM1_UP_IRQHandler         /* TIM1 Update */
    .weak   TIM1_TRG_COM_IRQHandler    /* TIM1 Trigger and Commutation */
    .weak   TIM1_CC_IRQHandler         /* TIM1 Capture Compare */
    .weak   TIM2_IRQHandler            /* TIM2 */
    .weak   TIM3_IRQHandler            /* TIM3 */
    .weak   TIM4_IRQHandler            /* TIM4 */
    .weak   I2C1_EV_IRQHandler         /* I2C1 Event */
    .weak   I2C1_ER_IRQHandler         /* I2C1 Error */
    .weak   I2C2_EV_IRQHandler         /* I2C2 Event */
    .weak   I2C2_ER_IRQHandler         /* I2C2 Error */
    .weak   SPI1_IRQHandler            /* SPI1 */
    .weak   SPI2_IRQHandler            /* SPI2 */
    .weak   USART1_IRQHandler          /* USART1 */
    .weak   USART2_IRQHandler          /* USART2 */
    .weak   USART3_IRQHandler          /* USART3 */
    .weak   EXTI15_10_IRQHandler       /* EXTI Line 15..10 */
    .weak   RTCAlarm_IRQHandler        /* RTC Alarm through EXTI Line */
    .weak   USBWakeUp_IRQHandler       /* USB Wakeup from suspend */
    .weak   USBFS_IRQHandler           /* USBFS */
    .weak   USBFSWakeUp_IRQHandler     /* USBFS Wake Up */
    .weak   ETH_IRQHandler             /* ETH global */
    .weak   ETHWakeUp_IRQHandler       /* ETHWakeUp */
    .weak   TIM5_IRQHandler            /* TIM5 */
    .weak   UART4_IRQHandler           /* UART4 */
    .weak   DMA1_Channel8_IRQHandler   /* DMA1 Channel8 */
    .weak   OSC32KCal_IRQHandler       /* OSC32 KCal */
    .weak   OSCWakeUp_IRQHandler       /* OSC Wake Up */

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
ADC1_2_IRQHandler:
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
USBFS_IRQHandler:
USBFSWakeUp_IRQHandler:
ETH_IRQHandler:
ETHWakeUp_IRQHandler:
TIM5_IRQHandler:
OSC32KCal_IRQHandler:
OSCWakeUp_IRQHandler:
UART4_IRQHandler:
DMA1_Channel8_IRQHandler:
1:
    j   1b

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
