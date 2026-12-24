/*
 * rtos_hooks.c - What happens when something goes badly wrong.
 *
 * FreeRTOS calls these functions ("hooks") when it detects a fatal error:
 *   - configASSERT failed: a FreeRTOS function was used wrongly, e.g. a
 *     non-FromISR function called from an interrupt, or an interrupt with
 *     too high a priority calling FreeRTOS (see FreeRTOSConfig.h).
 *   - a task used more stack than it was given (stack overflow).
 *   - the FreeRTOS heap is full (malloc failed).
 *
 * There is no safe way to continue, so each one switches off interrupts,
 * prints a line saying what happened (bypassing the normal buffered UART,
 * which needs interrupts), and blinks LD2 fast forever. A fast-blinking
 * LED therefore means "connect a terminal and read the FATAL line".
 * In the debugger, the call stack shows exactly where it came from.
 */
#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"

#include "gpio.h"
#include "timebase.h"
#include "uart.h"

#define LED_PORT GPIOA
#define LED_PIN  5u

void rtos_assert_failed(const char *file, int line);
void vApplicationStackOverflowHook(TaskHandle_t task, char *name);
void vApplicationMallocFailedHook(void);

static void fatal(const char *msg)
{
    __disable_irq();
    uart2_write_polled("\r\nFATAL: ");
    uart2_write_polled(msg);
    uart2_write_polled("\r\n");
    for (;;) {
        gpio_toggle(LED_PORT, LED_PIN);
        timebase_delay_ms(100);   /* TIM2 keeps counting without interrupts */
    }
}

void rtos_assert_failed(const char *file, int line)
{
    /* snprintf here is safe: nothing else runs any more after fatal(). */
    char msg[80];
    __disable_irq();
    snprintf(msg, sizeof msg, "assert failed in %s line %d", file, line);
    fatal(msg);
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    char msg[48];
    __disable_irq();
    snprintf(msg, sizeof msg, "stack overflow in task '%s'", name);
    fatal(msg);
}

void vApplicationMallocFailedHook(void)
{
    fatal("FreeRTOS heap full (raise configTOTAL_HEAP_SIZE)");
}
