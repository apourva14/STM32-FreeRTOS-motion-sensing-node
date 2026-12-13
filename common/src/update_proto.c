/*
 * update_proto.c - Byte-at-a-time frame parser for the update protocol.
 * Portable C, unit-tested on the host.
 */
#include "update_proto.h"

#include "crc32.h"

enum {
    ST_SOF,
    ST_CMD,
    ST_LEN0,
    ST_LEN1,
    ST_PAYLOAD,
    ST_CRC,
};

void upd_parser_reset(upd_parser_t *p)
{
    p->state = ST_SOF;
    p->pos = 0;
    p->len = 0;
    p->cmd = 0;
}

static uint32_t frame_crc(const upd_parser_t *p)
{
    const uint8_t hdr[3] = { p->cmd, (uint8_t)(p->len & 0xFFu), (uint8_t)(p->len >> 8) };
    uint32_t crc = crc32_mpeg2_update(CRC32_INIT, hdr, sizeof hdr);
    return crc32_mpeg2_update(crc, p->payload, p->len);
}

upd_parse_result_t upd_parser_feed(upd_parser_t *p, uint8_t byte)
{
    switch (p->state) {
    case ST_SOF:
        if (byte == UPD_SOF) {
            p->state = ST_CMD;
        }
        break;
    case ST_CMD:
        p->cmd = byte;
        p->state = ST_LEN0;
        break;
    case ST_LEN0:
        p->len = byte;
        p->state = ST_LEN1;
        break;
    case ST_LEN1:
        p->len |= (uint16_t)((uint16_t)byte << 8);
        if (p->len > UPD_MAX_PAYLOAD) {
            upd_parser_reset(p);      /* cannot be one of ours: resync */
            break;
        }
        p->pos = 0;
        p->state = (p->len == 0u) ? ST_CRC : ST_PAYLOAD;
        break;
    case ST_PAYLOAD:
        p->payload[p->pos++] = byte;
        if (p->pos == p->len) {
            p->pos = 0;
            p->state = ST_CRC;
        }
        break;
    case ST_CRC:
        p->crc_bytes[p->pos++] = byte;
        if (p->pos == 4u) {
            const uint32_t rx = (uint32_t)p->crc_bytes[0] | ((uint32_t)p->crc_bytes[1] << 8) |
                                ((uint32_t)p->crc_bytes[2] << 16) | ((uint32_t)p->crc_bytes[3] << 24);
            const bool ok = (rx == frame_crc(p));
            p->state = ST_SOF;
            p->pos = 0;
            return ok ? UPD_PARSE_FRAME_OK : UPD_PARSE_FRAME_BAD;
        }
        break;
    default:
        upd_parser_reset(p);
        break;
    }
    return UPD_PARSE_IN_PROGRESS;
}
