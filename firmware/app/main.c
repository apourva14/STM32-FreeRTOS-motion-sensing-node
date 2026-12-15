/*
 * main.c - Phase 1, step 2: 84 MHz clock and a 1 ms SysTick; LD2 blinks at
 * exactly 1 Hz (500 ms on, 500 ms off).
 *
 * Check on the real board: put a logic-analyzer probe on PA5 and measure the
 * period. It should be 1.000 s (+-1%, the accuracy of the HSI oscillator).
 */
#include <stdbool.h>
#include <stdint.h>

#include "clock.h"
#include "gpio.h"
#include "stm32f4xx.h"
#include "systick.h"

#define LED_PORT GPIOA
#define LED_PIN  5u

int main(void)
{
    const bool pll_ok = clock_init();
    systick_init(SystemCoreClock);

    gpio_clock_enable(LED_PORT);
    gpio_init_output(LED_PORT, LED_PIN, false);

    /* Without a UART yet, the LED is our only way to report a problem:
     * blink fast (5 Hz) if the PLL did not start. */
    const uint32_t half_period_ms = pll_ok ? 500u : 100u;

    for (;;) {
        gpio_toggle(LED_PORT, LED_PIN);
        delay_ms(half_period_ms);
    }
}
