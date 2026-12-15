/*
 * clock.h - Clock tree: 16 MHz HSI -> PLL -> 84 MHz system clock.
 *
 *   HSI 16 MHz --/M=8--> 2 MHz --xN=168--> VCO 336 MHz --/P=4--> SYSCLK 84 MHz
 *                                                       --/Q=7--> 48 MHz (USB, later)
 *   SYSCLK 84 MHz --AHB /1--> HCLK 84 MHz (CPU, DMA, memory)
 *                 --APB1 /2--> PCLK1 42 MHz (USART2, SPI2, I2C; max 45 MHz)
 *                 --APB2 /1--> PCLK2 84 MHz (SPI1, USART1, SYSCFG; max 90 MHz)
 *
 * Why HSI and not the external clock (HSE)? On the Nucleo-F446RE the 8 MHz
 * HSE comes from the ST-LINK chip and depends on solder-bridge settings.
 * HSI always works. Its accuracy (about 1%) is fine for UART and SPI.
 *
 * Why 84 MHz and not 180 MHz? 180 MHz also needs the PWR "over-drive" mode
 * and 5 flash wait states. 84 MHz is plenty for Phase 1 and keeps this file
 * short. Going to 180 MHz is a good exercise once everything works.
 *
 * Details and register values: docs/clocks.md.
 */
#ifndef CLOCK_H
#define CLOCK_H

#include <stdbool.h>
#include <stdint.h>

#define CLOCK_HSI_HZ     16000000u
#define CLOCK_SYSCLK_HZ  84000000u

/* Switch the system clock to the PLL at 84 MHz. Returns false if the PLL did
 * not lock in time; the chip then keeps running from HSI at 16 MHz. Updates
 * SystemCoreClock (declared by CMSIS in system_stm32f4xx.h). */
bool clock_init(void);

/* Current bus clocks in Hz, needed to compute UART baud rates and SPI speeds. */
uint32_t clock_hclk_hz(void);
uint32_t clock_pclk1_hz(void);
uint32_t clock_pclk2_hz(void);

#endif /* CLOCK_H */
