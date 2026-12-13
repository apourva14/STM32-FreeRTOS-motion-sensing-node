/*
 * ringbuf.h - Lock-free single-producer / single-consumer byte ring buffer.
 *
 * Used between an interrupt handler and a task (UART RX: ISR produces, task
 * consumes; UART TX: task produces, ISR consumes). With exactly one producer
 * and one consumer no lock is needed: the producer only writes `head`, the
 * consumer only writes `tail`, and each index is a single aligned 32-bit
 * store, which is atomic on Cortex-M.
 *
 * Capacity must be a power of two. Indices run freely and wrap naturally;
 * (head - tail) is the fill level, even across the 2^32 wrap.
 */
#ifndef RINGBUF_H
#define RINGBUF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *buf;
    uint32_t mask;            /* capacity - 1 */
    volatile uint32_t head;   /* written by the producer only */
    volatile uint32_t tail;   /* written by the consumer only */
} ringbuf_t;

/* capacity must be a power of two >= 2. Returns false otherwise. */
bool ringbuf_init(ringbuf_t *rb, uint8_t *storage, uint32_t capacity);

bool ringbuf_put(ringbuf_t *rb, uint8_t byte);    /* false if full  */
bool ringbuf_get(ringbuf_t *rb, uint8_t *byte);   /* false if empty */

uint32_t ringbuf_count(const ringbuf_t *rb);
uint32_t ringbuf_space(const ringbuf_t *rb);

/* Copy up to len bytes in; returns how many fitted. */
uint32_t ringbuf_write(ringbuf_t *rb, const uint8_t *data, uint32_t len);

#endif /* RINGBUF_H */
