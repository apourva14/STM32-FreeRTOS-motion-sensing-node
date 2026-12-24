/*
 * crc16.h - CRC-16/CCITT-FALSE: polynomial 0x1021, start value 0xFFFF,
 * no bit reflection, no final XOR.
 *
 * A CRC is a checksum that catches transmission errors far better than a
 * simple sum: any single wrong bit, any two wrong bits, any burst of up to
 * 16 wrong bits in a row is always detected. The sender computes it over the
 * frame and appends it; the receiver computes it again and compares.
 *
 * "CRC-16" alone is ambiguous: there are many variants with different
 * settings. Both sides must use exactly the same one. Check value of this
 * variant: crc16("123456789") = 0x29B1 (test it on both sides).
 * In Python: the host tool host/telemetry.py has the same function.
 */
#ifndef CRC16_H
#define CRC16_H

#include <stddef.h>
#include <stdint.h>

#define CRC16_INIT 0xFFFFu

/* Continue a CRC over more bytes: crc = crc16_update(CRC16_INIT, data, n). */
uint16_t crc16_update(uint16_t crc, const uint8_t *data, size_t len);

static inline uint16_t crc16(const uint8_t *data, size_t len)
{
    return crc16_update(CRC16_INIT, data, len);
}

#endif /* CRC16_H */
