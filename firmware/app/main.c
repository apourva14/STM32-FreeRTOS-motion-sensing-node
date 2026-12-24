/*
 * main.c - Phase 2: the same sensor, now run by FreeRTOS.
 *
 * main() only sets up the hardware every task needs, creates the tasks
 * and starts the scheduler. From then on FreeRTOS decides what runs:
 * always the highest-priority task that is ready (app/app.h has the
 * diagram, docs/rtos_design.md the reasoning):
 *
 *   sensor_task     prio 5  every IMU sample, 1000/s   (sensor_task.c)
 *   fusion_task     prio 4  Madgwick filter, 400/s     (fusion_task.c)
 *   telemetry_task  prio 3  frames to the Mac, 100/s   (telemetry_task.c)
 *   logger_task     prio 2  samples to the SD card     (logger_task.c)
 *   blink_task      prio 1  LD2 at 1 Hz                (this file)
 *
 * vTaskStartScheduler() never returns.
 *
 * Output: a few lines of plain text first (so a terminal shows that the
 * board started), then binary telemetry frames only. Read them with
 *   python3 host/telemetry.py /dev/tty.usbmodem*        (text)
 *   python3 host/telemetry_plot.py /dev/tty.usbmodem*   (live plot)
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"

#include "app.h"
#include "clock.h"
#include "gpio.h"
#include "stm32f4xx.h"
#include "timebase.h"
#include "uart.h"

#define LED_PORT GPIOA
#define LED_PIN  5u

/* Stack sizes in words (4 bytes). Tasks that call app_log() need more,
 * because vsnprintf uses several hundred bytes of stack. The STATUS frame
 * reports how much of each stack was never used: check it. */
#define STACK_SENSOR     512u
#define STACK_FUSION     384u
#define STACK_TELEMETRY  512u
#define STACK_LOGGER     768u
#define STACK_BLINK      128u

/* The Phase 0 blink, as the simplest possible task. */
static void blink_task(void *arg)
{
    (void)arg;
    /* Counting from tick 0 (when the scheduler started), not from "now":
     * this task first runs only after the sensor task has set up the IMU
     * (~70 ms, at a higher priority), but the LED still toggles at exactly
     * 0.5 s, 1.0 s, 1.5 s, ... */
    TickType_t last_wake = 0;
    for (;;) {
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(500));
        gpio_toggle(LED_PORT, LED_PIN);
    }
}

static void create_task(TaskFunction_t fn, const char *name, uint32_t stack_words,
                        UBaseType_t prio, TaskHandle_t *handle)
{
    if (xTaskCreate(fn, name, (configSTACK_DEPTH_TYPE)stack_words, NULL, prio, handle) != pdPASS) {
        printf("rtos: cannot create task %s (heap too small?)\n", name);
        for (;;) {
        }
    }
}

int main(void)
{
    const bool pll_ok = clock_init();

    /* TIM2 counts microseconds: time stamps, delays, CPU statistics.
     * Timers on APB1 run at twice PCLK1 when APB1 is divided (RM0390,
     * "Clocks"): 2 x 42 MHz = 84 MHz. */
    timebase_init(2u * clock_pclk1_hz());

    /* All 4 priority bits for "preemption priority", none for
     * "sub-priority". FreeRTOS requires this on Cortex-M. */
    NVIC_SetPriorityGrouping(0u);

    gpio_clock_enable(LED_PORT);
    gpio_init_output(LED_PORT, LED_PIN, false);

    uart2_init(clock_pclk1_hz(), 115200u);

    printf("\n\nmotion-node: Phase 2 (FreeRTOS)\n");
    printf("clock: %s, SYSCLK %lu Hz, PCLK1 %lu Hz, PCLK2 %lu Hz\n",
           pll_ok ? "PLL" : "HSI (PLL failed!)", (unsigned long)SystemCoreClock,
           (unsigned long)clock_pclk1_hz(), (unsigned long)clock_pclk2_hz());
    printf("telemetry: binary frames from here on (host/telemetry.py)\n");

    if (!app_init()) {
        printf("rtos: cannot create queues (heap too small?)\n");
        for (;;) {
        }
    }

    create_task(sensor_task, "sensor", STACK_SENSOR, PRIO_SENSOR, &g_sensor_task);
    create_task(fusion_task, "fusion", STACK_FUSION, PRIO_FUSION, &g_fusion_task);
    create_task(telemetry_task, "telemetry", STACK_TELEMETRY, PRIO_TELEMETRY, &g_telemetry_task);
    create_task(logger_task, "logger", STACK_LOGGER, PRIO_LOGGER, &g_logger_task);
    create_task(blink_task, "blink", STACK_BLINK, PRIO_BLINK, NULL);

    /* From here on, only the telemetry task may write to the UART. */
    vTaskStartScheduler();

    /* Only reached if there was not enough heap for the idle task. */
    for (;;) {
    }
}
