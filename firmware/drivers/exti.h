/*
 * exti.h - Turn a GPIO pin into an interrupt source (EXTI).
 *
 * The EXTI ("external interrupt") block has 16 lines for GPIO pins: line N
 * can watch pin N of ONE port (PA7 or PB7 or PC7 ..., not several). The
 * SYSCFG_EXTICR registers choose the port for each line.
 *
 * Several lines share one interrupt handler in the NVIC:
 *   lines 0..4  -> EXTI0_IRQn .. EXTI4_IRQn (one each)
 *   lines 5..9  -> EXTI9_5_IRQn     (shared: check EXTI->PR to see which)
 *   lines 10..15-> EXTI15_10_IRQn   (shared)
 * This helper configures the EXTI side; the caller enables the right NVIC
 * interrupt because only it knows the handler.
 */
#ifndef EXTI_H
#define EXTI_H

#include <stdint.h>

#include "stm32f4xx.h"

/* Configure pin `pin` of `port` as an input that raises an interrupt on a
 * rising edge (low -> high). */
void exti_init_rising(GPIO_TypeDef *port, uint32_t pin);

/* "Pending" bit: set by hardware on the edge, cleared by WRITING 1 to it.
 * Writing 0 does nothing, so a plain write (not |=) is correct and does not
 * clear other lines by accident. */
static inline void exti_clear_pending(uint32_t pin)
{
    EXTI->PR = 1u << pin;
}

static inline uint32_t exti_is_pending(uint32_t pin)
{
    return EXTI->PR & (1u << pin);
}

#endif /* EXTI_H */
