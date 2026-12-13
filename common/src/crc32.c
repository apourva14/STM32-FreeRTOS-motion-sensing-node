/*
 * crc32.c - Software CRC-32/MPEG-2 (MSB-first, poly 0x04C11DB7).
 *
 * Bit-by-bit on purpose: it is short, obviously correct and needs no RAM
 * table. The bootloader normally uses the hardware CRC unit and only falls
 * back to this one if the hardware self-test fails; checking a full 256 KB
 * slot this way takes ~50 ms at 168 MHz.
 *
 * Portable C: also compiled into the host unit tests.
 */
#include "crc32.h"

#define CRC32_POLY 0x04C11DB7u

uint32_t crc32_mpeg2_update(uint32_t crc, const uint8_t *data, size_t len)
{
    while (len--) {
        crc ^= (uint32_t)(*data++) << 24;
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 0x80000000u) ? (crc << 1) ^ CRC32_POLY : (crc << 1);
        }
    }
    return crc;
}

uint32_t crc32_stm32_words_update(uint32_t crc, const uint32_t *words, size_t nwords)
{
    for (size_t i = 0; i < nwords; i++) {
        const uint32_t w = words[i];
        const uint8_t be[4] = {
            (uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w
        };
        crc = crc32_mpeg2_update(crc, be, sizeof be);
    }
    return crc;
}
