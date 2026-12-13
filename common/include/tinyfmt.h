/*
 * tinyfmt.h - A small, reentrant snprintf.
 *
 * newlib's printf pulls in ~20 KB and is not safe to call from several
 * FreeRTOS tasks without extra locking. This one is a few hundred bytes, uses
 * only the caller's buffer and supports what the firmware needs:
 *
 *   %d %i %u %x %X %c %s %%   with optional '-' flag, '0' flag and width
 *   %.Nf                      float with N decimals (0-6, default 2); no width
 *   (pass unsigned/int, not uint32_t: on ARM uint32_t is `unsigned long`)
 *
 * Output is always NUL-terminated. Returns the number of characters written
 * (truncated output is not counted beyond the buffer).
 */
#ifndef TINYFMT_H
#define TINYFMT_H

#include <stdarg.h>
#include <stddef.h>

int tfmt_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);
int tfmt_snprintf(char *buf, size_t size, const char *fmt, ...)
    __attribute__((format(printf, 3, 4)));

#endif /* TINYFMT_H */
