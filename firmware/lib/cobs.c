/*
 * cobs.c - See cobs.h.
 */
#include "cobs.h"

size_t cobs_encode(const uint8_t *in, size_t len, uint8_t *out)
{
    size_t write = 1;      /* next free position in out          */
    size_t code_pos = 0;   /* where the current code byte goes   */
    uint8_t code = 1;      /* 1 + number of bytes in this piece  */

    for (size_t read = 0; read < len; read++) {
        if (in[read] == 0u) {
            /* End of a piece: write its code, start a new piece. The zero
             * itself is not copied: the code byte stands for it. */
            out[code_pos] = code;
            code_pos = write++;
            code = 1;
        } else {
            out[write++] = in[read];
            code++;
            if (code == 0xFFu) {
                /* A piece can hold at most 254 bytes. Close it with code
                 * 0xFF, which means "254 bytes and NO zero after them". */
                out[code_pos] = code;
                code_pos = write++;
                code = 1;
            }
        }
    }
    out[code_pos] = code;
    return write;
}

size_t cobs_decode(const uint8_t *in, size_t len, uint8_t *out)
{
    size_t read = 0;
    size_t write = 0;

    while (read < len) {
        const uint8_t code = in[read++];
        if (code == 0u) {
            return 0;   /* a zero cannot appear inside an encoded frame */
        }
        for (uint8_t i = 1; i < code; i++) {
            if (read >= len || in[read] == 0u) {
                return 0;   /* code says more bytes follow than there are */
            }
            out[write++] = in[read++];
        }
        /* Put back the zero the code byte stood for: not after a full
         * 254-byte piece (0xFF), and not after the last piece. */
        if (code != 0xFFu && read < len) {
            out[write++] = 0u;
        }
    }
    return write;
}
