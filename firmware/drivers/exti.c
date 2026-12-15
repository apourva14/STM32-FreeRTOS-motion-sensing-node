/*
 * exti.c - See exti.h. RM0390 chapters "System configuration controller
 * (SYSCFG)" and "Interrupts and events" (EXTI).
 */
#include "exti.h"

#include "gpio.h"

void exti_init_rising(GPIO_TypeDef *port, uint32_t pin)
{
    gpio_clock_enable(port);
    gpio_set_mode(port, pin, GPIO_MODE_INPUT);
    /* Pull-down: if the sensor is unplugged the pin reads 0 instead of
     * floating and producing random interrupts. */
    gpio_set_pull(port, pin, GPIO_PULL_DOWN);

    /* SYSCFG holds the port selection for the EXTI lines. Its clock is off
     * after reset like every other peripheral. */
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    (void)RCC->APB2ENR;

    /* EXTICR[0] covers lines 0-3, EXTICR[1] lines 4-7, and so on; 4 bits
     * per line. The value is the port number: A = 0, B = 1, C = 2, ...
     * For PC7: EXTICR[1], bits 15:12, value 2. */
    const uint32_t port_index = ((uint32_t)port - GPIOA_BASE) / 0x400u;
    const uint32_t reg = pin / 4u;
    const uint32_t shift = (pin % 4u) * 4u;
    SYSCFG->EXTICR[reg] = (SYSCFG->EXTICR[reg] & ~(0xFu << shift)) | (port_index << shift);

    EXTI->RTSR |= 1u << pin;     /* trigger on the rising edge  */
    EXTI->FTSR &= ~(1u << pin);  /* ...and not the falling one  */
    exti_clear_pending(pin);     /* forget any edge seen before now */
    EXTI->IMR |= 1u << pin;      /* unmask: let it reach the NVIC */
}
