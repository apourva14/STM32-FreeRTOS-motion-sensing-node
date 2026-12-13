/*
 * ringbuf.c - See ringbuf.h. Portable C, unit-tested on the host.
 */
#include "ringbuf.h"

/* Compiler barrier: keeps the data access and the index update in program
 * order. A single-core Cortex-M4 needs no hardware barrier for this. */
#define BARRIER() __asm volatile("" ::: "memory")

bool ringbuf_init(ringbuf_t *rb, uint8_t *storage, uint32_t capacity)
{
    if (capacity < 2u || (capacity & (capacity - 1u)) != 0u) {
        return false;
    }
    rb->buf = storage;
    rb->mask = capacity - 1u;
    rb->head = 0;
    rb->tail = 0;
    return true;
}

uint32_t ringbuf_count(const ringbuf_t *rb)
{
    return rb->head - rb->tail;
}

uint32_t ringbuf_space(const ringbuf_t *rb)
{
    return (rb->mask + 1u) - ringbuf_count(rb);
}

bool ringbuf_put(ringbuf_t *rb, uint8_t byte)
{
    const uint32_t head = rb->head;
    if (head - rb->tail > rb->mask) {
        return false;   /* full */
    }
    rb->buf[head & rb->mask] = byte;
    BARRIER();          /* data before index */
    rb->head = head + 1u;
    return true;
}

bool ringbuf_get(ringbuf_t *rb, uint8_t *byte)
{
    const uint32_t tail = rb->tail;
    if (rb->head == tail) {
        return false;   /* empty */
    }
    *byte = rb->buf[tail & rb->mask];
    BARRIER();          /* read data before releasing the slot */
    rb->tail = tail + 1u;
    return true;
}

uint32_t ringbuf_write(ringbuf_t *rb, const uint8_t *data, uint32_t len)
{
    uint32_t n = 0;
    while (n < len && ringbuf_put(rb, data[n])) {
        n++;
    }
    return n;
}
