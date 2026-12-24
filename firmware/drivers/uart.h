/*
 * uart.h - Interrupt-driven USART2 with ring buffers, and printf on top of it.
 *
 * USART2 (PA2 = TX, PA3 = RX) is wired to the ST-LINK, which shows up on
 * your Mac as a USB serial port:
 *     screen /dev/tty.usbmodem* 115200        (quit: Ctrl-A, then K)
 *
 * Sending: uart2_write() / printf() copy bytes into the TX ring buffer and
 *   return. The "TX register empty" (TXE) interrupt then moves one byte at a
 *   time into the hardware, and switches itself off when the buffer is empty.
 * Receiving: the "RX not empty" (RXNE) interrupt copies each byte into the
 *   RX ring buffer; uart2_read_byte() takes them out.
 *
 * Do not call printf from an interrupt handler: the TX buffer has a single
 * producer (main code), and printf may wait for space.
 */
#ifndef UART_H
#define UART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* pclk1_hz: the APB1 clock that drives USART2 (clock_pclk1_hz()). */
void uart2_init(uint32_t pclk1_hz, uint32_t baud);

/* Queue bytes for sending. Waits only if the TX buffer is full. */
void uart2_write(const void *data, size_t len);

/* Take one received byte. Returns false if nothing has arrived. */
bool uart2_read_byte(uint8_t *b);

/* Send without the buffer and without interrupts: waits for each byte to go
 * out. Slow, but it works with interrupts switched off, which is what the
 * fatal-error handlers (app/rtos_hooks.c) need. */
void uart2_write_polled(const char *s);

/* Received bytes that were lost because the RX buffer was full, or because
 * the hardware received a new byte before the last one was read (overrun). */
uint32_t uart2_rx_dropped(void);

#endif /* UART_H */
