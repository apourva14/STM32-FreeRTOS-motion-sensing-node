/*
 * stm32_flash.c - STM32F4 flash erase/program, register level.
 *
 * Sequence (RM0090 3.6.3 / 3.6.4):
 *   unlock: write KEY1 then KEY2 to FLASH_KEYR
 *   erase : wait !BSY, CR = SER | SNB(sector) | PSIZE, then set STRT, wait !BSY
 *   write : wait !BSY, CR = PG | PSIZE, write one word, wait !BSY, check SR
 *   lock  : set CR.LOCK
 *
 * PSIZE = x32 requires a 2.7-3.6 V supply, which is what the Discovery and
 * Nucleo boards provide.
 *
 * Renode note: its flash-controller model performs sector erases but does not
 * model BSY or the error flags, and lets plain writes through even without PG.
 * The code below is written for real silicon; it also works in Renode.
 */
#include "stm32_flash.h"

#include "stm32f4_regs.h"

#define FLASH_TIMEOUT_LOOPS 50000000u   /* > 4 s at 168 MHz: longer than any erase */

static flash_status_t wait_idle(void)
{
    for (uint32_t i = 0; i < FLASH_TIMEOUT_LOOPS; i++) {
        if ((FLASH_IF->SR & FLASH_SR_BSY) == 0u) {
            if (FLASH_IF->SR & FLASH_SR_ERRORS) {
                FLASH_IF->SR = FLASH_SR_ERRORS;   /* write-1-to-clear */
                return FLASH_ERR_HW;
            }
            return FLASH_OK;
        }
    }
    return FLASH_ERR_TIMEOUT;
}

static void unlock(void)
{
    if (FLASH_IF->CR & FLASH_CR_LOCK) {
        FLASH_IF->KEYR = FLASH_KEY1;
        FLASH_IF->KEYR = FLASH_KEY2;
    }
    /* Clear stale error flags from an earlier operation. */
    FLASH_IF->SR = FLASH_SR_ERRORS | FLASH_SR_EOP;
}

static void lock(void)
{
    FLASH_IF->CR = FLASH_CR_LOCK;
}

flash_status_t flash_erase_sector(uint32_t sector)
{
    unlock();
    flash_status_t st = wait_idle();
    if (st == FLASH_OK) {
        FLASH_IF->CR = FLASH_CR_SER | FLASH_CR_PSIZE_X32 |
                       ((sector << FLASH_CR_SNB_Pos) & FLASH_CR_SNB_Msk);
        FLASH_IF->CR |= FLASH_CR_STRT;
        cpu_dsb();
        st = wait_idle();
    }
    lock();
    return st;
}

flash_status_t flash_program(uint32_t dst, const void *src, uint32_t len)
{
    if ((dst & 3u) != 0u || (len & 3u) != 0u) {
        return FLASH_ERR_ALIGN;
    }
    const uint8_t *s = (const uint8_t *)src;

    unlock();
    flash_status_t st = wait_idle();
    if (st == FLASH_OK) {
        FLASH_IF->CR = FLASH_CR_PG | FLASH_CR_PSIZE_X32;
        for (uint32_t off = 0; off < len && st == FLASH_OK; off += 4u) {
            /* src may be unaligned (e.g. inside a received frame). */
            const uint32_t word = (uint32_t)s[off] | ((uint32_t)s[off + 1u] << 8) |
                                  ((uint32_t)s[off + 2u] << 16) | ((uint32_t)s[off + 3u] << 24);
            volatile uint32_t *p = (volatile uint32_t *)(dst + off);
            *p = word;
            cpu_dsb();
            st = wait_idle();
            if (st == FLASH_OK && *p != word) {
                st = FLASH_ERR_VERIFY;
            }
        }
    }
    lock();
    return st;
}
