/*
 * telemetry.h - Build binary telemetry frames (pure C, no hardware).
 *
 * Every frame, before encoding (all numbers little-endian, i.e. low byte
 * first, which is how the Cortex-M stores them in memory):
 *
 *   [type:1][seq:2][t_us:4][payload: depends on type][crc16:2]
 *
 *   type     what the payload is (TLM_TYPE_...)
 *   seq      +1 for every frame sent; a gap on the receiver = lost frames
 *   t_us     microseconds since power-on (wraps after 71 minutes)
 *   crc16    CRC-16/CCITT-FALSE over everything before it (see crc16.h)
 *
 * On the wire: COBS(frame) followed by one 0x00 byte (see cobs.h).
 * The full description, field by field, is in docs/telemetry.md, and the
 * matching decoder is host/telemetry.py.
 */
#ifndef TELEMETRY_H
#define TELEMETRY_H

#include <stddef.h>
#include <stdint.h>

#include "cobs.h"

enum {
    TLM_TYPE_STATE  = 1,   /* orientation + latest sample, 100 per second */
    TLM_TYPE_STATUS = 2,   /* health counters and timing, once per second */
    TLM_TYPE_TEXT   = 3,   /* a short text message (ASCII)                */
};

#define TLM_HEADER_LEN      7u     /* type + seq + t_us */
#define TLM_CRC_LEN         2u
#define TLM_MAX_PAYLOAD     96u
#define TLM_MAX_FRAME       (TLM_HEADER_LEN + TLM_MAX_PAYLOAD + TLM_CRC_LEN)
/* Room for the encoded frame plus its 0x00 terminator. */
#define TLM_MAX_WIRE        (COBS_MAX_ENCODED(TLM_MAX_FRAME) + 1u)

/* Build one frame and COBS-encode it into out (TLM_MAX_WIRE bytes), with
 * the terminating 0x00. Returns the number of bytes to send, or 0 if the
 * payload is too long. */
size_t tlm_build(uint8_t type, uint16_t seq, uint32_t t_us,
                 const uint8_t *payload, size_t payload_len, uint8_t *out);

/* Helpers to write values into a payload buffer, low byte first. Each
 * returns the position just after what it wrote. */
uint8_t *tlm_put_u8(uint8_t *p, uint8_t v);
uint8_t *tlm_put_u16(uint8_t *p, uint16_t v);
uint8_t *tlm_put_u32(uint8_t *p, uint32_t v);
uint8_t *tlm_put_f32(uint8_t *p, float v);

#endif /* TELEMETRY_H */
