/*
 * clock.c - See clock.h. Registers: RM0390, "Reset and clock control" and "Embedded Flash memory" chapters.
 */
#include "clock.h"

#include "stm32f4xx.h"

/* CMSIS (system_stm32f4xx.h) declares this; we own it. Start value: HSI. */
uint32_t SystemCoreClock = CLOCK_HSI_HZ;

static uint32_t s_pclk1_hz = CLOCK_HSI_HZ;
static uint32_t s_pclk2_hz = CLOCK_HSI_HZ;

/* Wait until (reg & mask) == value, or give up after a while. Hardware that
 * never becomes ready (broken crystal, wrong setting) must not hang the
 * program forever without telling anyone. */
static bool wait_for(volatile uint32_t *reg, uint32_t mask, uint32_t value)
{
    for (uint32_t i = 0; i < 1000000u; i++) {
        if ((*reg & mask) == value) {
            return true;
        }
    }
    return false;
}

bool clock_init(void)
{
    /* 1. Flash wait states, BEFORE the clock gets faster.
     *    Flash cannot be read in one cycle at high speed. At 3.3 V the F446
     *    needs 2 wait states up to 90 MHz (RM0390, flash wait-state table). With too few
     *    the CPU reads garbage instructions and crashes in strange ways.
     *    Also turn on the prefetch buffer and the instruction/data caches,
     *    which hide most of the wait-state cost. */
    FLASH->ACR = FLASH_ACR_LATENCY_2WS | FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;
    if (!wait_for(&FLASH->ACR, FLASH_ACR_LATENCY, FLASH_ACR_LATENCY_2WS)) {
        return false;
    }

    /* 2. Configure the PLL (it must be off while we do this; it is off
     *    after reset). The VCO input (HSI / M) should be 1-2 MHz; 2 MHz
     *    gives the least jitter. VCO output must be 100-432 MHz.
     *    PLLP field: 0 = /2, 1 = /4, 2 = /6, 3 = /8.
     *    PLLR must not be 0 or 1 even though we do not use its output. */
    RCC->PLLCFGR = (8u   << RCC_PLLCFGR_PLLM_Pos)   /* 16 MHz / 8   = 2 MHz   */
                 | (168u << RCC_PLLCFGR_PLLN_Pos)   /* 2 MHz * 168  = 336 MHz */
                 | (1u   << RCC_PLLCFGR_PLLP_Pos)   /* 336 MHz / 4  = 84 MHz  */
                 | (7u   << RCC_PLLCFGR_PLLQ_Pos)   /* 336 MHz / 7  = 48 MHz  */
                 | (2u   << RCC_PLLCFGR_PLLR_Pos)
                 | RCC_PLLCFGR_PLLSRC_HSI;

    RCC->CR |= RCC_CR_PLLON;
    if (!wait_for(&RCC->CR, RCC_CR_PLLRDY, RCC_CR_PLLRDY)) {
        return false;   /* PLL did not lock: stay on HSI */
    }

    /* 3. Bus prescalers, before the switch, so APB1 never exceeds 45 MHz. */
    RCC->CFGR = (RCC->CFGR & ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2))
              | RCC_CFGR_HPRE_DIV1     /* AHB  = 84 MHz */
              | RCC_CFGR_PPRE1_DIV2    /* APB1 = 42 MHz */
              | RCC_CFGR_PPRE2_DIV1;   /* APB2 = 84 MHz */

    /* 4. Switch the system clock to the PLL and wait until the hardware
     *    reports that the switch happened (SWS = "system clock switch status"). */
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    if (!wait_for(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_PLL)) {
        return false;
    }

    SystemCoreClock = CLOCK_SYSCLK_HZ;
    s_pclk1_hz = CLOCK_SYSCLK_HZ / 2u;
    s_pclk2_hz = CLOCK_SYSCLK_HZ;
    return true;
}

uint32_t clock_hclk_hz(void)
{
    return SystemCoreClock;
}

uint32_t clock_pclk1_hz(void)
{
    return s_pclk1_hz;
}

uint32_t clock_pclk2_hz(void)
{
    return s_pclk2_hz;
}
