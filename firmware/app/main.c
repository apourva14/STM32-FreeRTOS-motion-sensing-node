/*
 * main.c - Phase 1, step 1: blink LD2 (PA5) with a busy-wait delay.
 *
 * The CPU runs from its 16 MHz internal oscillator (HSI), which is what it
 * uses after reset. Step 2 replaces the crude delay with SysTick.
 */
#include <stdint.h>

#include "stm32f4xx.h"

int main(void)
{
    /* Every peripheral starts with its clock off. Writing to a peripheral
     * whose clock is off does nothing, so always enable the clock first. */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;

    /* MODER has 2 bits per pin: 00 input, 01 output, 10 alternate function,
     * 11 analog. PA5 -> 01 (output). Clear both bits, then set the low one. */
    GPIOA->MODER &= ~(3u << (5 * 2));
    GPIOA->MODER |= (1u << (5 * 2));

    for (;;) {
        GPIOA->ODR ^= (1u << 5);   /* toggle the LED */

        /* "volatile" stops the compiler from deleting this loop as useless.
         * The real delay depends on clock speed and optimisation: crude. */
        for (volatile uint32_t i = 0; i < 400000u; i++) {
        }
    }
}
