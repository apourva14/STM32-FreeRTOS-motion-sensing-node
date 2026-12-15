/*
 * gpio.h - Small helpers for STM32F4 GPIO pins (RM0390, "General-purpose I/Os" chapter).
 *
 * Each GPIO port (GPIOA, GPIOB, ...) has 16 pins. A pin is configured
 * through several registers, each with a field per pin:
 *   MODER   2 bits/pin: input, output, alternate function (AF) or analog
 *   OTYPER  1 bit/pin : push-pull or open-drain
 *   OSPEEDR 2 bits/pin: how fast the output edges are (higher = more noise)
 *   PUPDR   2 bits/pin: no pull, pull-up or pull-down resistor
 *   AFR[2]  4 bits/pin: which peripheral drives the pin in AF mode
 *                       (AFR[0] for pins 0-7, AFR[1] for pins 8-15)
 *   IDR / ODR          : input / output data
 *   BSRR               : write 1 to bit n to set pin n, bit n+16 to reset it
 *
 * These helpers only hide the bit arithmetic; read them once and you will
 * see they do exactly what the comments above say.
 */
#ifndef GPIO_H
#define GPIO_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32f4xx.h"

typedef enum {
    GPIO_MODE_INPUT  = 0,
    GPIO_MODE_OUTPUT = 1,
    GPIO_MODE_AF     = 2,
    GPIO_MODE_ANALOG = 3,
} gpio_mode_t;

typedef enum {
    GPIO_PULL_NONE = 0,
    GPIO_PULL_UP   = 1,
    GPIO_PULL_DOWN = 2,
} gpio_pull_t;

typedef enum {
    GPIO_SPEED_LOW    = 0,
    GPIO_SPEED_MEDIUM = 1,
    GPIO_SPEED_FAST   = 2,
    GPIO_SPEED_HIGH   = 3,
} gpio_speed_t;

/* Turn on the clock of a GPIO port (GPIOA..GPIOH). */
void gpio_clock_enable(GPIO_TypeDef *port);

void gpio_set_mode(GPIO_TypeDef *port, uint32_t pin, gpio_mode_t mode);
void gpio_set_pull(GPIO_TypeDef *port, uint32_t pin, gpio_pull_t pull);
void gpio_set_speed(GPIO_TypeDef *port, uint32_t pin, gpio_speed_t speed);

/* Put a pin in alternate-function mode and select which function (0-15).
 * The AF number for each pin/peripheral is in the datasheet's
 * "alternate function mapping" table. */
void gpio_set_af(GPIO_TypeDef *port, uint32_t pin, uint32_t af);

/* Configure a pin as a push-pull output and set its starting level. */
void gpio_init_output(GPIO_TypeDef *port, uint32_t pin, bool initial_level);

/* BSRR writes are atomic: no read-modify-write, so they are safe even if an
 * interrupt changes another pin of the same port at the same moment. */
static inline void gpio_write(GPIO_TypeDef *port, uint32_t pin, bool level)
{
    port->BSRR = level ? (1u << pin) : (1u << (pin + 16u));
}

static inline bool gpio_read(GPIO_TypeDef *port, uint32_t pin)
{
    return (port->IDR & (1u << pin)) != 0u;
}

/* Toggle by reading the current output level and writing the opposite via
 * BSRR (one atomic write, unlike "ODR ^= ..."). */
static inline void gpio_toggle(GPIO_TypeDef *port, uint32_t pin)
{
    const bool is_high = (port->ODR & (1u << pin)) != 0u;
    gpio_write(port, pin, !is_high);
}

#endif /* GPIO_H */
