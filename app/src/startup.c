/*
 * startup.c - Application reset handler, vector table and fault handler.
 *
 * Written in C rather than assembly so it is easy to read. The vector table
 * uses designated initialisers: entries not listed point at Default_Handler.
 */
#include <stdint.h>

#include "app.h"
#include "stm32f4_regs.h"

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
int main(void);

void Reset_Handler(void);
void Default_Handler(void);
void HardFault_Handler(void);

/* Handlers provided elsewhere (FreeRTOS port and drivers). */
void SVC_Handler(void);
void PendSV_Handler(void);
void SysTick_Handler(void);
void USART2_IRQHandler(void);
void EXTI0_IRQHandler(void);

uint32_t SystemCoreClock = 16000000u;   /* HSI until system_clock_init() */

extern const uint32_t g_vector_table[];

void Reset_Handler(void)
{
    /* Enable the FPU (CP10/CP11 full access) before any float instruction. */
    SCB_CPACR |= (0xFu << 20);
    cpu_dsb();
    cpu_isb();

    /* Point VTOR at our table. The bootloader already did this, but doing it
     * here too means the image also runs when loaded directly by a debugger. */
    SCB->VTOR = (uint32_t)g_vector_table;

    uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata;) {
        *dst++ = *src++;
    }
    for (uint32_t *dst = &_sbss; dst < &_ebss;) {
        *dst++ = 0;
    }

    main();
    for (;;) {
    }
}

void Default_Handler(void)
{
    app_panic("unexpected interrupt", SCB->ICSR & 0x1FFu);
}

/* Print the fault status registers and reset. On a trial image the reset
 * counts against its trial budget, so a crashing update is rolled back. */
void HardFault_Handler(void)
{
    app_panic("HardFault", SCB->CFSR);
}

#define VEC(n) (16 + (n))

/* The range initialiser fills every IRQ entry with Default_Handler; the
 * entries after it override individual IRQs. GCC warns about the override
 * unless told that it is intended. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Woverride-init"
__attribute__((section(".isr_vector"), used))
const uint32_t g_vector_table[16 + NUM_IRQS] = {
    [0]  = (uint32_t)&_estack,
    [1]  = (uint32_t)Reset_Handler,
    [2]  = (uint32_t)Default_Handler,     /* NMI        */
    [3]  = (uint32_t)HardFault_Handler,
    [4]  = (uint32_t)HardFault_Handler,   /* MemManage  */
    [5]  = (uint32_t)HardFault_Handler,   /* BusFault   */
    [6]  = (uint32_t)HardFault_Handler,   /* UsageFault */
    [11] = (uint32_t)SVC_Handler,
    [12] = (uint32_t)Default_Handler,     /* DebugMon   */
    [14] = (uint32_t)PendSV_Handler,
    [15] = (uint32_t)SysTick_Handler,

    [VEC(0) ... VEC(NUM_IRQS - 1)] = (uint32_t)Default_Handler,
    [VEC(EXTI0_IRQn)]  = (uint32_t)EXTI0_IRQHandler,
    [VEC(USART2_IRQn)] = (uint32_t)USART2_IRQHandler,
};
#pragma GCC diagnostic pop
