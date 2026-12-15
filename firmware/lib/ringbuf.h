/*
 * ringbuf.h - A byte FIFO ("ring buffer") shared by an interrupt handler and
 * normal code. Pure C, no hardware access: it compiles on your Mac too and is
 * unit-tested there in Phase 4.
 *
 * How it works:
 *   - buf[] is a fixed array used in a circle.
 *   - head counts bytes ever pushed, tail counts bytes ever popped. They only
 *     go up and wrap around naturally at 65536.
 *   - head - tail = how many bytes are waiting (unsigned maths makes this
 *     right even after the wrap).
 *   - The array index is the count masked with (RB_SIZE - 1), which is why
 *     RB_SIZE must be a power of two.
 *
 * Why no lock is needed: exactly ONE producer and ONE consumer. The producer
 * (e.g. the UART RX interrupt) is the only code that writes head; the
 * consumer (e.g. main) is the only code that writes tail. Each side reads
 * the other's index but never changes it. A 16-bit aligned store is a single
 * instruction on Cortex-M, so the other side never sees half an update.
 * With two producers (say, main AND an interrupt both printing) this breaks:
 * you would need to disable interrupts around push.
 */
#ifndef RINGBUF_H
#define RINGBUF_H

#include <stdbool.h>
#include <stdint.h>

#define RB_SIZE 256u   /* power of two: the index wraps with a mask */

typedef struct {
    volatile uint16_t head;   /* written only by the producer */
    volatile uint16_t tail;   /* written only by the consumer */
    uint8_t buf[RB_SIZE];
} ringbuf_t;

void ringbuf_init(ringbuf_t *rb);
bool ringbuf_push(ringbuf_t *rb, uint8_t b);    /* false if full  */
bool ringbuf_pop(ringbuf_t *rb, uint8_t *b);    /* false if empty */
uint16_t ringbuf_count(const ringbuf_t *rb);    /* bytes waiting  */

#endif /* RINGBUF_H */
