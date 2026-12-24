/*
 * timebase.h - A free-running microsecond clock on timer TIM2.
 *
 * Why not SysTick any more? In Phase 2 FreeRTOS takes over SysTick for its
 * own tick. We still want:
 *   - time stamps for every IMU sample (microseconds, in telemetry and logs)
 *   - busy-wait delays that work BEFORE the scheduler starts (IMU set-up)
 *   - a fast counter for FreeRTOS's per-task CPU-time statistics
 * TIM2 is a 32-bit timer. Counting at 1 MHz, it wraps around after
 * 2^32 us = 71.6 minutes. Subtracting two readings as uint32_t still gives
 * the right interval across a wrap (as long as the interval is < 71 min).
 *
 * Clock: TIM2 sits on APB1 (42 MHz), but because APB1 is divided by 2 the
 * timer gets 2 x 42 = 84 MHz (RM0390, clock tree: "timer clocks"). The
 * prescaler divides by 84 to get 1 MHz.
 */
#ifndef TIMEBASE_H
#define TIMEBASE_H

#include <stdint.h>

#include "stm32f4xx.h"

void timebase_init(uint32_t timer_clock_hz);

/* Microseconds since timebase_init(). */
static inline uint32_t timebase_us(void)
{
    return TIM2->CNT;
}

/* Busy-wait. Fine at start-up; inside tasks prefer vTaskDelay(), which lets
 * other tasks run while waiting. */
void timebase_delay_us(uint32_t us);
void timebase_delay_ms(uint32_t ms);

#endif /* TIMEBASE_H */
