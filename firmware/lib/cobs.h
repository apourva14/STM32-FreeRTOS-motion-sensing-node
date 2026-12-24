/*
 * cobs.h - Consistent Overhead Byte Stuffing (Cheshire & Baker, 1999).
 *
 * The problem: we send binary frames over a serial line. How does the
 * receiver know where one frame ends and the next begins, especially after a
 * byte got lost? Answer: reserve one byte value, 0x00, to mean "end of frame",
 * and make sure it never appears INSIDE a frame.
 *
 * COBS removes every 0x00 from the data. It splits the data at each zero and
 * writes, before each piece, a "code" byte = (length of the piece + 1). The
 * zeros themselves are left out; the receiver puts them back. Overhead: one
 * byte per 254 bytes of data, at most.
 *
 *   data:     11 22 00 33           (4 bytes, one zero)
 *   encoded:  03 11 22 02 33        (5 bytes, no zero)
 *   on wire:  03 11 22 02 33 00     (the 00 marks the end)
 *
 *   03 = "2 bytes follow, then a zero"   02 = "1 byte follows" (last piece)
 *
 * If the receiver starts in the middle of a frame, it simply waits for the
 * next 0x00 and starts from there.
 */
#ifndef COBS_H
#define COBS_H

#include <stddef.h>
#include <stdint.h>

/* Largest possible encoded size for len input bytes (without the 0x00). */
#define COBS_MAX_ENCODED(len) ((len) + ((len) / 254u) + 1u)

/* Encode len bytes from in into out (which must hold COBS_MAX_ENCODED(len)).
 * Returns the number of bytes written. Does NOT add the final 0x00. */
size_t cobs_encode(const uint8_t *in, size_t len, uint8_t *out);

/* Decode len bytes (without the final 0x00) from in into out (which must
 * hold len bytes). Returns the decoded length, or 0 if the input is not
 * valid COBS (e.g. contains a 0x00, or a code points past the end). */
size_t cobs_decode(const uint8_t *in, size_t len, uint8_t *out);

#endif /* COBS_H */
