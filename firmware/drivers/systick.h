/*
 * systick.h - A 1 ms time base from the Cortex-M SysTick timer.
 *
 * SysTick is a 24-bit down-counter inside the CPU core (not an ST
 * peripheral; see the "SysTick timer" section of PM0214). It counts CPU clock cycles from LOAD
 * down to 0, then reloads and raises the SysTick exception. With
 * LOAD = (cpu_hz / 1000) - 1 that happens every millisecond, and the
 * handler adds 1 to a counter.
 *
 * In Phase 2, FreeRTOS takes over SysTick for its own tick, and this file
 * goes away.
 */
#ifndef SYSTICK_H
#define SYSTICK_H

#include <stdint.h>

/* Start the 1 ms tick. cpu_hz: the current core clock (SystemCoreClock). */
void systick_init(uint32_t cpu_hz);

/* Milliseconds since systick_init(). Wraps after ~49.7 days; compare times
 * with subtraction (now - start >= duration), which still works across the
 * wrap because the arithmetic is unsigned. */
uint32_t millis(void);

/* Busy-wait for at least ms milliseconds. Interrupts keep running. */
void delay_ms(uint32_t ms);

#endif /* SYSTICK_H */
