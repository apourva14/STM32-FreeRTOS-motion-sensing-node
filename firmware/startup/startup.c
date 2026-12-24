/*
 * startup.c - What runs between reset and main(), plus the vector table.
 *
 * At reset the Cortex-M4 reads two words from the start of flash
 * (0x08000000, aliased to address 0):
 *   word 0: the initial value of the stack pointer (top of RAM)
 *   word 1: the address of Reset_Handler
 * Those two words are the first entries of the vector table below. The rest
 * of the table holds the address of the handler for every exception and
 * interrupt, in the exact order the hardware expects:
 *   position = 16 + IRQ number  (positions 0-15 are Cortex-M system exceptions)
 * A handler in the wrong position means the wrong code runs, so this table
 * was generated from the IRQn_Type list in stm32f446xx.h (RM0390, "Vector table" in the interrupts chapter).
 *
 * Every handler is a "weak alias" of Default_Handler: if you write a function
 * with the same name anywhere (e.g. USART2_IRQHandler in uart.c), the linker
 * uses yours instead. If an interrupt fires that you did not write a handler
 * for, Default_Handler catches it in an endless loop so you can see it in
 * the debugger.
 */
#include <stdint.h>

#include "stm32f4xx.h"

/* Symbols defined by the linker script (firmware/startup/boot.ld). Only their
 * addresses matter: &_sdata is where .data starts in RAM, and so on. */
extern uint32_t _estack;   /* top of RAM: initial stack pointer          */
extern uint32_t _sidata;   /* where the .data initial values sit in flash */
extern uint32_t _sdata;    /* start of .data in RAM                      */
extern uint32_t _edata;    /* end of .data in RAM                        */
extern uint32_t _sbss;     /* start of .bss in RAM                       */
extern uint32_t _ebss;     /* end of .bss in RAM                         */

int main(void);

void Reset_Handler(void);
void Default_Handler(void);

#define WEAK_DEFAULT __attribute__((weak, alias("Default_Handler")))

/* Cortex-M4 system exceptions */
void NMI_Handler(void)        WEAK_DEFAULT;
void HardFault_Handler(void)  WEAK_DEFAULT;
void MemManage_Handler(void)  WEAK_DEFAULT;
void BusFault_Handler(void)   WEAK_DEFAULT;
void UsageFault_Handler(void) WEAK_DEFAULT;
void SVC_Handler(void)        WEAK_DEFAULT;
void DebugMon_Handler(void)   WEAK_DEFAULT;
void PendSV_Handler(void)     WEAK_DEFAULT;
void SysTick_Handler(void)    WEAK_DEFAULT;

/* STM32F446 peripheral interrupts */
void WWDG_IRQHandler(void) WEAK_DEFAULT;
void PVD_IRQHandler(void) WEAK_DEFAULT;
void TAMP_STAMP_IRQHandler(void) WEAK_DEFAULT;
void RTC_WKUP_IRQHandler(void) WEAK_DEFAULT;
void FLASH_IRQHandler(void) WEAK_DEFAULT;
void RCC_IRQHandler(void) WEAK_DEFAULT;
void EXTI0_IRQHandler(void) WEAK_DEFAULT;
void EXTI1_IRQHandler(void) WEAK_DEFAULT;
void EXTI2_IRQHandler(void) WEAK_DEFAULT;
void EXTI3_IRQHandler(void) WEAK_DEFAULT;
void EXTI4_IRQHandler(void) WEAK_DEFAULT;
void DMA1_Stream0_IRQHandler(void) WEAK_DEFAULT;
void DMA1_Stream1_IRQHandler(void) WEAK_DEFAULT;
void DMA1_Stream2_IRQHandler(void) WEAK_DEFAULT;
void DMA1_Stream3_IRQHandler(void) WEAK_DEFAULT;
void DMA1_Stream4_IRQHandler(void) WEAK_DEFAULT;
void DMA1_Stream5_IRQHandler(void) WEAK_DEFAULT;
void DMA1_Stream6_IRQHandler(void) WEAK_DEFAULT;
void ADC_IRQHandler(void) WEAK_DEFAULT;
void CAN1_TX_IRQHandler(void) WEAK_DEFAULT;
void CAN1_RX0_IRQHandler(void) WEAK_DEFAULT;
void CAN1_RX1_IRQHandler(void) WEAK_DEFAULT;
void CAN1_SCE_IRQHandler(void) WEAK_DEFAULT;
void EXTI9_5_IRQHandler(void) WEAK_DEFAULT;
void TIM1_BRK_TIM9_IRQHandler(void) WEAK_DEFAULT;
void TIM1_UP_TIM10_IRQHandler(void) WEAK_DEFAULT;
void TIM1_TRG_COM_TIM11_IRQHandler(void) WEAK_DEFAULT;
void TIM1_CC_IRQHandler(void) WEAK_DEFAULT;
void TIM2_IRQHandler(void) WEAK_DEFAULT;
void TIM3_IRQHandler(void) WEAK_DEFAULT;
void TIM4_IRQHandler(void) WEAK_DEFAULT;
void I2C1_EV_IRQHandler(void) WEAK_DEFAULT;
void I2C1_ER_IRQHandler(void) WEAK_DEFAULT;
void I2C2_EV_IRQHandler(void) WEAK_DEFAULT;
void I2C2_ER_IRQHandler(void) WEAK_DEFAULT;
void SPI1_IRQHandler(void) WEAK_DEFAULT;
void SPI2_IRQHandler(void) WEAK_DEFAULT;
void USART1_IRQHandler(void) WEAK_DEFAULT;
void USART2_IRQHandler(void) WEAK_DEFAULT;
void USART3_IRQHandler(void) WEAK_DEFAULT;
void EXTI15_10_IRQHandler(void) WEAK_DEFAULT;
void RTC_Alarm_IRQHandler(void) WEAK_DEFAULT;
void OTG_FS_WKUP_IRQHandler(void) WEAK_DEFAULT;
void TIM8_BRK_TIM12_IRQHandler(void) WEAK_DEFAULT;
void TIM8_UP_TIM13_IRQHandler(void) WEAK_DEFAULT;
void TIM8_TRG_COM_TIM14_IRQHandler(void) WEAK_DEFAULT;
void TIM8_CC_IRQHandler(void) WEAK_DEFAULT;
void DMA1_Stream7_IRQHandler(void) WEAK_DEFAULT;
void FMC_IRQHandler(void) WEAK_DEFAULT;
void SDIO_IRQHandler(void) WEAK_DEFAULT;
void TIM5_IRQHandler(void) WEAK_DEFAULT;
void SPI3_IRQHandler(void) WEAK_DEFAULT;
void UART4_IRQHandler(void) WEAK_DEFAULT;
void UART5_IRQHandler(void) WEAK_DEFAULT;
void TIM6_DAC_IRQHandler(void) WEAK_DEFAULT;
void TIM7_IRQHandler(void) WEAK_DEFAULT;
void DMA2_Stream0_IRQHandler(void) WEAK_DEFAULT;
void DMA2_Stream1_IRQHandler(void) WEAK_DEFAULT;
void DMA2_Stream2_IRQHandler(void) WEAK_DEFAULT;
void DMA2_Stream3_IRQHandler(void) WEAK_DEFAULT;
void DMA2_Stream4_IRQHandler(void) WEAK_DEFAULT;
void CAN2_TX_IRQHandler(void) WEAK_DEFAULT;
void CAN2_RX0_IRQHandler(void) WEAK_DEFAULT;
void CAN2_RX1_IRQHandler(void) WEAK_DEFAULT;
void CAN2_SCE_IRQHandler(void) WEAK_DEFAULT;
void OTG_FS_IRQHandler(void) WEAK_DEFAULT;
void DMA2_Stream5_IRQHandler(void) WEAK_DEFAULT;
void DMA2_Stream6_IRQHandler(void) WEAK_DEFAULT;
void DMA2_Stream7_IRQHandler(void) WEAK_DEFAULT;
void USART6_IRQHandler(void) WEAK_DEFAULT;
void I2C3_EV_IRQHandler(void) WEAK_DEFAULT;
void I2C3_ER_IRQHandler(void) WEAK_DEFAULT;
void OTG_HS_EP1_OUT_IRQHandler(void) WEAK_DEFAULT;
void OTG_HS_EP1_IN_IRQHandler(void) WEAK_DEFAULT;
void OTG_HS_WKUP_IRQHandler(void) WEAK_DEFAULT;
void OTG_HS_IRQHandler(void) WEAK_DEFAULT;
void DCMI_IRQHandler(void) WEAK_DEFAULT;
void FPU_IRQHandler(void) WEAK_DEFAULT;
void SPI4_IRQHandler(void) WEAK_DEFAULT;
void SAI1_IRQHandler(void) WEAK_DEFAULT;
void SAI2_IRQHandler(void) WEAK_DEFAULT;
void QUADSPI_IRQHandler(void) WEAK_DEFAULT;
void CEC_IRQHandler(void) WEAK_DEFAULT;
void SPDIF_RX_IRQHandler(void) WEAK_DEFAULT;
void FMPI2C1_EV_IRQHandler(void) WEAK_DEFAULT;
void FMPI2C1_ER_IRQHandler(void) WEAK_DEFAULT;

typedef void (*isr_t)(void);

/* "section" puts the table in .isr_vector, which the linker script places at
 * the very start of flash. "used" stops the compiler from removing it (no C
 * code refers to it). */
__attribute__((section(".isr_vector"), used))
const isr_t g_vector_table[16 + 97] = {
    (isr_t)&_estack,                  /*   0: initial stack pointer */
    Reset_Handler,                    /*   1 */
    NMI_Handler,                      /*   2 */
    HardFault_Handler,                /*   3 */
    MemManage_Handler,                /*   4 */
    BusFault_Handler,                 /*   5 */
    UsageFault_Handler,               /*   6 */
    0, 0, 0, 0,                       /*   7-10: reserved */
    SVC_Handler,                      /*  11 */
    DebugMon_Handler,                 /*  12 */
    0,                                /*  13: reserved */
    PendSV_Handler,                   /*  14 */
    SysTick_Handler,                  /*  15 */
    WWDG_IRQHandler,                  /*  16: IRQ  0 */
    PVD_IRQHandler,                   /*  17: IRQ  1 */
    TAMP_STAMP_IRQHandler,            /*  18: IRQ  2 */
    RTC_WKUP_IRQHandler,              /*  19: IRQ  3 */
    FLASH_IRQHandler,                 /*  20: IRQ  4 */
    RCC_IRQHandler,                   /*  21: IRQ  5 */
    EXTI0_IRQHandler,                 /*  22: IRQ  6 */
    EXTI1_IRQHandler,                 /*  23: IRQ  7 */
    EXTI2_IRQHandler,                 /*  24: IRQ  8 */
    EXTI3_IRQHandler,                 /*  25: IRQ  9 */
    EXTI4_IRQHandler,                 /*  26: IRQ 10 */
    DMA1_Stream0_IRQHandler,          /*  27: IRQ 11 */
    DMA1_Stream1_IRQHandler,          /*  28: IRQ 12 */
    DMA1_Stream2_IRQHandler,          /*  29: IRQ 13 */
    DMA1_Stream3_IRQHandler,          /*  30: IRQ 14 */
    DMA1_Stream4_IRQHandler,          /*  31: IRQ 15 */
    DMA1_Stream5_IRQHandler,          /*  32: IRQ 16 */
    DMA1_Stream6_IRQHandler,          /*  33: IRQ 17 */
    ADC_IRQHandler,                   /*  34: IRQ 18 */
    CAN1_TX_IRQHandler,               /*  35: IRQ 19 */
    CAN1_RX0_IRQHandler,              /*  36: IRQ 20 */
    CAN1_RX1_IRQHandler,              /*  37: IRQ 21 */
    CAN1_SCE_IRQHandler,              /*  38: IRQ 22 */
    EXTI9_5_IRQHandler,               /*  39: IRQ 23 */
    TIM1_BRK_TIM9_IRQHandler,         /*  40: IRQ 24 */
    TIM1_UP_TIM10_IRQHandler,         /*  41: IRQ 25 */
    TIM1_TRG_COM_TIM11_IRQHandler,    /*  42: IRQ 26 */
    TIM1_CC_IRQHandler,               /*  43: IRQ 27 */
    TIM2_IRQHandler,                  /*  44: IRQ 28 */
    TIM3_IRQHandler,                  /*  45: IRQ 29 */
    TIM4_IRQHandler,                  /*  46: IRQ 30 */
    I2C1_EV_IRQHandler,               /*  47: IRQ 31 */
    I2C1_ER_IRQHandler,               /*  48: IRQ 32 */
    I2C2_EV_IRQHandler,               /*  49: IRQ 33 */
    I2C2_ER_IRQHandler,               /*  50: IRQ 34 */
    SPI1_IRQHandler,                  /*  51: IRQ 35 */
    SPI2_IRQHandler,                  /*  52: IRQ 36 */
    USART1_IRQHandler,                /*  53: IRQ 37 */
    USART2_IRQHandler,                /*  54: IRQ 38 */
    USART3_IRQHandler,                /*  55: IRQ 39 */
    EXTI15_10_IRQHandler,             /*  56: IRQ 40 */
    RTC_Alarm_IRQHandler,             /*  57: IRQ 41 */
    OTG_FS_WKUP_IRQHandler,           /*  58: IRQ 42 */
    TIM8_BRK_TIM12_IRQHandler,        /*  59: IRQ 43 */
    TIM8_UP_TIM13_IRQHandler,         /*  60: IRQ 44 */
    TIM8_TRG_COM_TIM14_IRQHandler,    /*  61: IRQ 45 */
    TIM8_CC_IRQHandler,               /*  62: IRQ 46 */
    DMA1_Stream7_IRQHandler,          /*  63: IRQ 47 */
    FMC_IRQHandler,                   /*  64: IRQ 48 */
    SDIO_IRQHandler,                  /*  65: IRQ 49 */
    TIM5_IRQHandler,                  /*  66: IRQ 50 */
    SPI3_IRQHandler,                  /*  67: IRQ 51 */
    UART4_IRQHandler,                 /*  68: IRQ 52 */
    UART5_IRQHandler,                 /*  69: IRQ 53 */
    TIM6_DAC_IRQHandler,              /*  70: IRQ 54 */
    TIM7_IRQHandler,                  /*  71: IRQ 55 */
    DMA2_Stream0_IRQHandler,          /*  72: IRQ 56 */
    DMA2_Stream1_IRQHandler,          /*  73: IRQ 57 */
    DMA2_Stream2_IRQHandler,          /*  74: IRQ 58 */
    DMA2_Stream3_IRQHandler,          /*  75: IRQ 59 */
    DMA2_Stream4_IRQHandler,          /*  76: IRQ 60 */
    0,                                /*  77: IRQ 61 reserved */
    0,                                /*  78: IRQ 62 reserved */
    CAN2_TX_IRQHandler,               /*  79: IRQ 63 */
    CAN2_RX0_IRQHandler,              /*  80: IRQ 64 */
    CAN2_RX1_IRQHandler,              /*  81: IRQ 65 */
    CAN2_SCE_IRQHandler,              /*  82: IRQ 66 */
    OTG_FS_IRQHandler,                /*  83: IRQ 67 */
    DMA2_Stream5_IRQHandler,          /*  84: IRQ 68 */
    DMA2_Stream6_IRQHandler,          /*  85: IRQ 69 */
    DMA2_Stream7_IRQHandler,          /*  86: IRQ 70 */
    USART6_IRQHandler,                /*  87: IRQ 71 */
    I2C3_EV_IRQHandler,               /*  88: IRQ 72 */
    I2C3_ER_IRQHandler,               /*  89: IRQ 73 */
    OTG_HS_EP1_OUT_IRQHandler,        /*  90: IRQ 74 */
    OTG_HS_EP1_IN_IRQHandler,         /*  91: IRQ 75 */
    OTG_HS_WKUP_IRQHandler,           /*  92: IRQ 76 */
    OTG_HS_IRQHandler,                /*  93: IRQ 77 */
    DCMI_IRQHandler,                  /*  94: IRQ 78 */
    0,                                /*  95: IRQ 79 reserved */
    0,                                /*  96: IRQ 80 reserved */
    FPU_IRQHandler,                   /*  97: IRQ 81 */
    0,                                /*  98: IRQ 82 reserved */
    0,                                /*  99: IRQ 83 reserved */
    SPI4_IRQHandler,                  /* 100: IRQ 84 */
    0,                                /* 101: IRQ 85 reserved */
    0,                                /* 102: IRQ 86 reserved */
    SAI1_IRQHandler,                  /* 103: IRQ 87 */
    0,                                /* 104: IRQ 88 reserved */
    0,                                /* 105: IRQ 89 reserved */
    0,                                /* 106: IRQ 90 reserved */
    SAI2_IRQHandler,                  /* 107: IRQ 91 */
    QUADSPI_IRQHandler,               /* 108: IRQ 92 */
    CEC_IRQHandler,                   /* 109: IRQ 93 */
    SPDIF_RX_IRQHandler,              /* 110: IRQ 94 */
    FMPI2C1_EV_IRQHandler,            /* 111: IRQ 95 */
    FMPI2C1_ER_IRQHandler,            /* 112: IRQ 96 */
};

void Reset_Handler(void)
{
    /* 1. Enable the FPU (coprocessors CP10 and CP11, full access) before any
     *    floating-point instruction runs. We compile with -mfloat-abi=hard,
     *    so the compiler may use FPU registers anywhere, even in memcpy. */
    SCB->CPACR |= (0xFu << 20);
    __DSB();
    __ISB();

    /* Tell the CPU where the vector table is (VTOR = Vector Table Offset
     * Register). At reset it reads it from address 0, which the chip maps
     * to flash, so this changes nothing yet; but FreeRTOS checks VTOR to
     * make sure its handlers are installed, and the Phase 3 bootloader will
     * start the app from a different flash address. */
    SCB->VTOR = (uint32_t)g_vector_table;

    /* 2. Copy initialised global variables (.data) from flash to RAM. */
    uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata;) {
        *dst++ = *src++;
    }

    /* 3. Zero the uninitialised globals (.bss): C promises they start at 0. */
    for (uint32_t *dst = &_sbss; dst < &_ebss;) {
        *dst++ = 0;
    }

    main();

    /* main() should never return on a microcontroller; if it does, stop. */
    for (;;) {
    }
}

void Default_Handler(void)
{
    /* An exception or interrupt without a handler fired. In the debugger, the
     * low 9 bits of SCB->ICSR (VECTACTIVE) tell you which one:
     * vector number = 16 + IRQ number. */
    for (;;) {
    }
}
