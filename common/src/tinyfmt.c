/*
 * tinyfmt.c - See tinyfmt.h. Portable C, unit-tested on the host.
 */
#include "tinyfmt.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    char *buf;
    size_t size;
    size_t len;
} out_t;

static void put(out_t *o, char c)
{
    if (o->len + 1u < o->size) {
        o->buf[o->len] = c;
    }
    o->len++;
}

/* Emit digits of v (base 10 or 16) with padding. */
static void put_uint(out_t *o, uint32_t v, unsigned base, bool upper, bool neg,
                     int width, bool zero_pad, bool left)
{
    char tmp[12];
    int n = 0;
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    do {
        tmp[n++] = digits[v % base];
        v /= base;
    } while (v != 0u);

    int total = n + (neg ? 1 : 0);
    int pad = (width > total) ? width - total : 0;

    if (!left && !zero_pad) {
        while (pad-- > 0) put(o, ' ');
    }
    if (neg) {
        put(o, '-');
    }
    if (!left && zero_pad) {
        while (pad-- > 0) put(o, '0');
    }
    while (n > 0) {
        put(o, tmp[--n]);
    }
    if (left) {
        while (pad-- > 0) put(o, ' ');
    }
}

static void put_float(out_t *o, float v, int decimals)
{
    static const uint32_t pow10[] = { 1u, 10u, 100u, 1000u, 10000u, 100000u, 1000000u };
    if (v != v) {                 /* NaN */
        put(o, 'n'); put(o, 'a'); put(o, 'n');
        return;
    }
    bool neg = v < 0.0f;
    if (neg) {
        v = -v;
    }
    if (v >= 4.0e9f) {            /* would overflow the integer part */
        if (neg) put(o, '-');
        put(o, 'o'); put(o, 'v'); put(o, 'f');
        return;
    }
    uint32_t ip = (uint32_t)v;
    uint32_t frac = (uint32_t)((v - (float)ip) * (float)pow10[decimals] + 0.5f);
    if (frac >= pow10[decimals]) {
        ip++;
        frac -= pow10[decimals];
    }
    /* "-0.00" looks odd in telemetry; print "0.00" instead. */
    if (neg && (ip != 0u || frac != 0u)) {
        put(o, '-');
    }
    put_uint(o, ip, 10, false, false, 0, false, false);
    if (decimals > 0) {
        put(o, '.');
        put_uint(o, frac, 10, false, false, decimals, true, false);
    }
}

int tfmt_vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    out_t o = { buf, size, 0 };

    for (const char *p = fmt; *p != '\0'; p++) {
        if (*p != '%') {
            put(&o, *p);
            continue;
        }
        p++;
        bool left = false, zero_pad = false;
        int width = 0, precision = -1;

        for (;; p++) {
            if (*p == '-') left = true;
            else if (*p == '0') zero_pad = true;
            else break;
        }
        while (*p >= '0' && *p <= '9') {
            width = width * 10 + (*p++ - '0');
        }
        if (*p == '.') {
            p++;
            precision = 0;
            while (*p >= '0' && *p <= '9') {
                precision = precision * 10 + (*p++ - '0');
            }
        }
        while (*p == 'l') {
            p++;
        }

        switch (*p) {
        case 'd':
        case 'i': {
            int32_t v = (int32_t)va_arg(ap, int);
            uint32_t mag = (v < 0) ? (uint32_t)(-(v + 1)) + 1u : (uint32_t)v;
            put_uint(&o, mag, 10, false, v < 0, width, zero_pad, left);
            break;
        }
        case 'u':
            put_uint(&o, (uint32_t)va_arg(ap, unsigned), 10, false, false, width, zero_pad, left);
            break;
        case 'x':
        case 'X':
            put_uint(&o, (uint32_t)va_arg(ap, unsigned), 16, *p == 'X', false, width, zero_pad, left);
            break;
        case 'c':
            put(&o, (char)va_arg(ap, int));
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (s == NULL) s = "(null)";
            int n = 0;
            while (s[n] != '\0') n++;
            int pad = (width > n) ? width - n : 0;
            if (!left) while (pad-- > 0) put(&o, ' ');
            while (*s != '\0') put(&o, *s++);
            if (left) while (pad-- > 0) put(&o, ' ');
            break;
        }
        case 'f': {
            int dec = (precision < 0) ? 2 : (precision > 6 ? 6 : precision);
            put_float(&o, (float)va_arg(ap, double), dec);
            break;
        }
        case '%':
            put(&o, '%');
            break;
        case '\0':
            p--;          /* lone '%' at the end: stop */
            break;
        default:
            put(&o, '%');
            put(&o, *p);
            break;
        }
    }

    if (size > 0u) {
        buf[(o.len < size) ? o.len : size - 1u] = '\0';
    }
    return (int)((o.len < size) ? o.len : (size > 0u ? size - 1u : 0u));
}

int tfmt_snprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = tfmt_vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return n;
}
