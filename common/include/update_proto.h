/*
 * update_proto.h - Framing for firmware updates over UART.
 *
 * Host -> device frame:
 *   +------+-----+---------+-------------+----------------------------+
 *   | 0xA5 | cmd | len (2) | payload     | crc32 (4)                  |
 *   +------+-----+---------+-------------+----------------------------+
 *   len and crc are little-endian. crc is CRC-32/MPEG-2 (crc32_mpeg2_update,
 *   init 0xFFFFFFFF) over the bytes cmd, len and payload.
 *
 * Device -> host response: 4 bytes
 *   0xA5, cmd | 0x80, status, info
 *
 * 0xA5 never appears in the bootloader's ASCII log text, so the host can
 * resynchronise on it even if log lines are interleaved with responses.
 *
 * Commands:
 *   HELLO  ()                        -> info = slot the updater will write (0=A, 1=B)
 *   BEGIN  (512-byte image header)   -> checks header, erases the target slot
 *   DATA   (u32 offset, data...)     -> programs data at slot + offset; offset
 *                                       >= 0x200 (the header is written last)
 *   END    ()                        -> verifies the image CRC, writes the
 *                                       header, marks the slot for a trial boot,
 *                                       resets
 *   REBOOT ()                        -> resets without changing anything
 *
 * The host waits for each response before sending the next frame, so the
 * device never has to receive while it erases or programs flash.
 * tools/fwupdate.py implements the host side.
 */
#ifndef UPDATE_PROTO_H
#define UPDATE_PROTO_H

#include <stdbool.h>
#include <stdint.h>

#define UPD_SOF            0xA5u
#define UPD_MAX_DATA       1024u                      /* bytes per DATA frame */
#define UPD_MAX_PAYLOAD    (UPD_MAX_DATA + 4u)        /* + offset field       */

enum {
    UPD_CMD_HELLO  = 0x01,
    UPD_CMD_BEGIN  = 0x02,
    UPD_CMD_DATA   = 0x03,
    UPD_CMD_END    = 0x04,
    UPD_CMD_REBOOT = 0x05,
};

enum {
    UPD_OK = 0,
    UPD_ERR_FRAME_CRC,     /* frame corrupted in transit: resend          */
    UPD_ERR_UNKNOWN_CMD,
    UPD_ERR_STATE,         /* e.g. DATA before BEGIN                      */
    UPD_ERR_HEADER,        /* image header rejected                       */
    UPD_ERR_WRONG_SLOT,    /* image linked for the other slot             */
    UPD_ERR_OFFSET,        /* DATA outside the image or unaligned         */
    UPD_ERR_FLASH,         /* erase/program/verify failed                 */
    UPD_ERR_IMAGE_CRC,     /* END: received image does not match header   */
    UPD_ERR_LENGTH,        /* payload length wrong for the command        */
};

typedef enum {
    UPD_PARSE_IN_PROGRESS,
    UPD_PARSE_FRAME_OK,    /* a complete frame with a good CRC is ready */
    UPD_PARSE_FRAME_BAD,   /* a complete frame arrived with a bad CRC   */
} upd_parse_result_t;

typedef struct {
    /* public, valid after UPD_PARSE_FRAME_OK */
    uint8_t  cmd;
    uint16_t len;
    uint8_t  payload[UPD_MAX_PAYLOAD];
    /* private */
    uint8_t  state;
    uint16_t pos;
    uint8_t  crc_bytes[4];
} upd_parser_t;

void upd_parser_reset(upd_parser_t *p);

/* Feed one received byte. Bytes outside a frame (log text, noise) are
 * skipped until the next 0xA5. Oversized frames are dropped. */
upd_parse_result_t upd_parser_feed(upd_parser_t *p, uint8_t byte);

#endif /* UPDATE_PROTO_H */
