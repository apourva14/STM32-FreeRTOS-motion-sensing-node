/*
 * gpio.c - See gpio.h.
 */
#include "gpio.h"

void gpio_clock_enable(GPIO_TypeDef *port)
{
    /* GPIO ports are 0x400 bytes apart starting at GPIOA, and their clock
     * enable bits in RCC->AHB1ENR are in the same order: bit 0 = GPIOA,
     * bit 1 = GPIOB, ... */
    const uint32_t index = ((uint32_t)port - GPIOA_BASE) / 0x400u;
    RCC->AHB1ENR |= (1u << index);

    /* Read the register back: this makes the CPU wait until the clock is
     * really on before the next access to the port (RM0390 notes a short
     * delay after enabling a peripheral clock in the RCC chapter). */
    (void)RCC->AHB1ENR;
}

void gpio_set_mode(GPIO_TypeDef *port, uint32_t pin, gpio_mode_t mode)
{
    port->MODER = (port->MODER & ~(3u << (pin * 2u))) | ((uint32_t)mode << (pin * 2u));
}

void gpio_set_pull(GPIO_TypeDef *port, uint32_t pin, gpio_pull_t pull)
{
    port->PUPDR = (port->PUPDR & ~(3u << (pin * 2u))) | ((uint32_t)pull << (pin * 2u));
}

void gpio_set_speed(GPIO_TypeDef *port, uint32_t pin, gpio_speed_t speed)
{
    port->OSPEEDR = (port->OSPEEDR & ~(3u << (pin * 2u))) | ((uint32_t)speed << (pin * 2u));
}

void gpio_set_af(GPIO_TypeDef *port, uint32_t pin, uint32_t af)
{
    const uint32_t reg = pin / 8u;            /* AFR[0]: pins 0-7, AFR[1]: pins 8-15 */
    const uint32_t shift = (pin % 8u) * 4u;   /* 4 bits per pin */
    port->AFR[reg] = (port->AFR[reg] & ~(0xFu << shift)) | ((af & 0xFu) << shift);
    gpio_set_mode(port, pin, GPIO_MODE_AF);
}

void gpio_init_output(GPIO_TypeDef *port, uint32_t pin, bool initial_level)
{
    /* Set the level first, so the pin does not glitch when it becomes an
     * output. OTYPER bit = 0 means push-pull. */
    gpio_write(port, pin, initial_level);
    port->OTYPER &= ~(1u << pin);
    gpio_set_mode(port, pin, GPIO_MODE_OUTPUT);
}
