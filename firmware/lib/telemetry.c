/*
 * telemetry.c - See telemetry.h.
 */
#include "telemetry.h"

#include <string.h>

#include "crc16.h"

uint8_t *tlm_put_u8(uint8_t *p, uint8_t v)
{
    *p++ = v;
    return p;
}

uint8_t *tlm_put_u16(uint8_t *p, uint16_t v)
{
    *p++ = (uint8_t)(v & 0xFFu);
    *p++ = (uint8_t)(v >> 8);
    return p;
}

uint8_t *tlm_put_u32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++) {
        *p++ = (uint8_t)(v >> (8 * i));
    }
    return p;
}

uint8_t *tlm_put_f32(uint8_t *p, float v)
{
    /* A float is 4 bytes in IEEE-754 format, the same on the STM32 and on
     * your Mac. memcpy is the safe way to get at those bytes in C. */
    uint32_t bits;
    memcpy(&bits, &v, sizeof bits);
    return tlm_put_u32(p, bits);
}

size_t tlm_build(uint8_t type, uint16_t seq, uint32_t t_us,
                 const uint8_t *payload, size_t payload_len, uint8_t *out)
{
    if (payload_len > TLM_MAX_PAYLOAD) {
        return 0;
    }

    uint8_t frame[TLM_MAX_FRAME];
    uint8_t *p = frame;
    p = tlm_put_u8(p, type);
    p = tlm_put_u16(p, seq);
    p = tlm_put_u32(p, t_us);
    memcpy(p, payload, payload_len);
    p += payload_len;

    const uint16_t crc = crc16(frame, (size_t)(p - frame));
    p = tlm_put_u16(p, crc);

    const size_t n = cobs_encode(frame, (size_t)(p - frame), out);
    out[n] = 0x00u;   /* end-of-frame marker */
    return n + 1u;
}
