/*
 * crc32.h - CRC-32 as computed by the STM32F4 hardware CRC unit.
 *
 * The STM32F4 CRC unit computes CRC-32/MPEG-2: polynomial 0x04C11DB7,
 * initial value 0xFFFFFFFF, no input/output reflection, no final XOR.
 * It consumes 32-bit words, most-significant byte first. Because the Cortex-M
 * is little-endian, a word stored in memory as bytes b0 b1 b2 b3 is fed to the
 * CRC engine as b3 b2 b1 b0.
 *
 * Every image CRC in this project uses those "STM32 word" semantics, so the
 * bootloader can use either the hardware unit or this software version, and
 * tools/sign_image.py can reproduce the same value on a PC.
 */
#ifndef CRC32_H
#define CRC32_H

#include <stddef.h>
#include <stdint.h>

#define CRC32_INIT 0xFFFFFFFFu

/* Byte-oriented CRC-32/MPEG-2. Check value for "123456789" is 0x0376E6E7. */
uint32_t crc32_mpeg2_update(uint32_t crc, const uint8_t *data, size_t len);

/* STM32 hardware semantics: feed each 32-bit word MSB first. */
uint32_t crc32_stm32_words_update(uint32_t crc, const uint32_t *words, size_t nwords);

static inline uint32_t crc32_stm32_words(const uint32_t *words, size_t nwords)
{
    return crc32_stm32_words_update(CRC32_INIT, words, nwords);
}

#endif /* CRC32_H */
