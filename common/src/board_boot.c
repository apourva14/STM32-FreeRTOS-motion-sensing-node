/*
 * board_boot.c - Hardware CRC unit + flash-backed boot-control store.
 */
#include "board_boot.h"

#include "crc32.h"
#include "flash_layout.h"
#include "stm32_flash.h"
#include "stm32f4_regs.h"

static bool s_hw_crc_ok;

static uint32_t hw_crc_raw(const uint32_t *words, size_t nwords)
{
    CRC_UNIT->CR = CRC_CR_RESET;   /* DR = 0xFFFFFFFF */
    for (size_t i = 0; i < nwords; i++) {
        CRC_UNIT->DR = words[i];
    }
    return CRC_UNIT->DR;
}

bool hw_crc_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_CRCEN;
    (void)RCC->AHB1ENR;   /* read back: the clock is on before first access */

    /* Self-test with a known vector: the CRC of 0x12345678 is 0xDF8A8A2B. */
    static const uint32_t probe[2] = { 0x12345678u, 0xA5A5A5A5u };
    s_hw_crc_ok = (hw_crc_raw(probe, 1) == 0xDF8A8A2Bu) &&
                  (hw_crc_raw(probe, 2) == crc32_stm32_words(probe, 2));
    return s_hw_crc_ok;
}

uint32_t hw_crc_words(const uint32_t *words, size_t nwords)
{
    return s_hw_crc_ok ? hw_crc_raw(words, nwords) : crc32_stm32_words(words, nwords);
}

/* ---- Boot-control store on flash sectors 2 and 3 ------------------------ */

static int store_erase(void *ctx, unsigned which)
{
    (void)ctx;
    return flash_erase_sector(which ? BOOTCTL_SECTOR1_NUM : BOOTCTL_SECTOR0_NUM) == FLASH_OK ? 0 : -1;
}

static int store_program(void *ctx, const uint8_t *dst, const void *src, uint32_t len)
{
    (void)ctx;
    return flash_program((uint32_t)dst, src, len) == FLASH_OK ? 0 : -1;
}

const bootctl_store_t g_bootctl_store = {
    .sector = { (const uint8_t *)BOOTCTL_SECTOR0_ADDR, (const uint8_t *)BOOTCTL_SECTOR1_ADDR },
    .sector_size = BOOTCTL_SECTOR_SIZE,
    .ctx = 0,
    .erase = store_erase,
    .program = store_program,
};
