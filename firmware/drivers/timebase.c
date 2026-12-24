/*
 * timebase.c - See timebase.h. RM0390 chapter "General-purpose timers
 * (TIM2 to TIM5)".
 */
#include "timebase.h"

void timebase_init(uint32_t timer_clock_hz)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    (void)RCC->APB1ENR;

    TIM2->CR1 = 0;                                 /* stopped while we set it up */
    TIM2->PSC = timer_clock_hz / 1000000u - 1u;    /* 84 MHz / 84 = 1 MHz        */
    TIM2->ARR = 0xFFFFFFFFu;                       /* count all the way to 2^32-1 */
    TIM2->CNT = 0;
    /* The prescaler value is only loaded at the next "update event". Force
     * one now (UG bit), otherwise the first wrap-around would run at 84 MHz. */
    TIM2->EGR = TIM_EGR_UG;
    TIM2->SR = 0;
    TIM2->CR1 = TIM_CR1_CEN;                       /* start counting */
}

void timebase_delay_us(uint32_t us)
{
    const uint32_t start = timebase_us();
    while ((uint32_t)(timebase_us() - start) < us) {
    }
}

void timebase_delay_ms(uint32_t ms)
{
    while (ms-- > 0u) {
        timebase_delay_us(1000u);
    }
}
