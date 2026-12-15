/*
 * main.c - Phase 1, step 3: printf over the ST-LINK serial port and an echo
 * test. LD2 keeps blinking at 1 Hz, now without blocking: main checks the
 * time instead of waiting, so it can also answer the UART.
 *
 * On the Mac:  screen /dev/tty.usbmodem* 115200   and type something.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "clock.h"
#include "gpio.h"
#include "stm32f4xx.h"
#include "systick.h"
#include "uart.h"

#define LED_PORT GPIOA
#define LED_PIN  5u

int main(void)
{
    const bool pll_ok = clock_init();
    systick_init(SystemCoreClock);

    gpio_clock_enable(LED_PORT);
    gpio_init_output(LED_PORT, LED_PIN, false);

    uart2_init(clock_pclk1_hz(), 115200u);

    printf("\n\nmotion-node: Phase 1 bring-up\n");
    printf("clock: %s, SYSCLK %lu Hz, PCLK1 %lu Hz, PCLK2 %lu Hz\n",
           pll_ok ? "PLL" : "HSI (PLL failed!)", (unsigned long)SystemCoreClock,
           (unsigned long)clock_pclk1_hz(), (unsigned long)clock_pclk2_hz());
    printf("Type something: every character is echoed back.\n");

    uint32_t last_blink_ms = millis();

    for (;;) {
        /* Blink: "has 500 ms passed since the last toggle?" Never blocks. */
        if (millis() - last_blink_ms >= 500u) {
            last_blink_ms += 500u;
            gpio_toggle(LED_PORT, LED_PIN);
        }

        /* Echo: send back whatever arrives. Enter (CR) becomes a new line. */
        uint8_t c;
        while (uart2_read_byte(&c)) {
            if (c == '\r') {
                uart2_write("\r\n", 2);
            } else {
                uart2_write(&c, 1);
            }
        }
    }
}
