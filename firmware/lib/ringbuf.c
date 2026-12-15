/*
 * ringbuf.c - See ringbuf.h.
 */
#include "ringbuf.h"

_Static_assert((RB_SIZE & (RB_SIZE - 1u)) == 0u, "RB_SIZE must be a power of two");
_Static_assert(RB_SIZE <= 32768u, "head - tail must fit in 16 bits");

/* A "compiler barrier": tells the compiler not to move memory accesses across
 * this line. head/tail are volatile, but buf[] is not, and C allows the
 * compiler to reorder a plain store after a volatile one. Without the barrier
 * the index could be published before the byte is in the array, and the
 * other side could read a stale byte. (On a single-core Cortex-M the CPU
 * itself does not reorder these, so no hardware barrier is needed.) */
#define COMPILER_BARRIER() __asm volatile("" ::: "memory")

void ringbuf_init(ringbuf_t *rb)
{
    rb->head = 0;
    rb->tail = 0;
}

uint16_t ringbuf_count(const ringbuf_t *rb)
{
    return (uint16_t)(rb->head - rb->tail);
}

bool ringbuf_push(ringbuf_t *rb, uint8_t b)
{
    const uint16_t head = rb->head;
    if ((uint16_t)(head - rb->tail) >= RB_SIZE) {
        return false;                       /* full */
    }
    rb->buf[head & (RB_SIZE - 1u)] = b;     /* 1. store the byte          */
    COMPILER_BARRIER();
    rb->head = (uint16_t)(head + 1u);       /* 2. then publish it         */
    return true;
}

bool ringbuf_pop(ringbuf_t *rb, uint8_t *b)
{
    const uint16_t tail = rb->tail;
    if (rb->head == tail) {
        return false;                       /* empty */
    }
    *b = rb->buf[tail & (RB_SIZE - 1u)];    /* 1. read the byte           */
    COMPILER_BARRIER();
    rb->tail = (uint16_t)(tail + 1u);       /* 2. then free its slot      */
    return true;
}
