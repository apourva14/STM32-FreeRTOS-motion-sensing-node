/*
 * systick.c - See systick.h.
 */
#include "systick.h"

#include "stm32f4xx.h"

/* volatile: changed by the interrupt handler, read by normal code. Without
 * it the compiler may keep the value in a register and never see it change.
 * A 32-bit aligned read is a single instruction on Cortex-M, so reading it
 * cannot be "torn" by the interrupt. */
static volatile uint32_t s_ms_ticks;

void systick_init(uint32_t cpu_hz)
{
    SysTick->LOAD = (cpu_hz / 1000u) - 1u;   /* counts LOAD..0: LOAD+1 cycles */
    SysTick->VAL = 0;                         /* start a fresh period */

    /* Lowest urgency (15): timekeeping must not delay UART or DMA handlers. */
    NVIC_SetPriority(SysTick_IRQn, 15);

    /* CTRL = 7: CLKSOURCE (bit 2, use the CPU clock) | TICKINT (bit 1, raise
     * the exception) | ENABLE (bit 0). */
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_TICKINT_Msk | SysTick_CTRL_ENABLE_Msk;
}

/* Overrides the weak alias in startup.c: same name, so the vector table
 * now points here. */
void SysTick_Handler(void)
{
    s_ms_ticks++;
}

uint32_t millis(void)
{
    return s_ms_ticks;
}

void delay_ms(uint32_t ms)
{
    const uint32_t start = s_ms_ticks;
    while ((s_ms_ticks - start) < ms) {
        /* spin */
    }
}
