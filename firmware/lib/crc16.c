/*
 * crc16.c - See crc16.h.
 *
 * Bit-by-bit version: short and easy to check against the definition. A
 * table-driven version is about 8x faster but needs a 512-byte table; for
 * ~60-byte frames 100 times per second this one costs well under 1% CPU.
 */
#include "crc16.h"

uint16_t crc16_update(uint16_t crc, const uint8_t *data, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (int bit = 0; bit < 8; bit++) {
            /* Shift left; if a 1 fell out of the top, "subtract" (XOR)
             * the polynomial. This is long division in binary. */
            if (crc & 0x8000u) {
                crc = (uint16_t)((crc << 1) ^ 0x1021u);
            } else {
                crc = (uint16_t)(crc << 1);
            }
        }
    }
    return crc;
}
