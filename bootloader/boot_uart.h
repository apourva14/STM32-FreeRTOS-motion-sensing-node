/*
 * boot_uart.h - Polled USART2 (PA2 TX / PA3 RX, 115200 8N1) for the bootloader.
 *
 * The bootloader keeps the CPU on the 16 MHz internal oscillator (HSI): fewer
 * things can go wrong before the application is running, and the HSI needs no
 * crystal. So APB1 = 16 MHz here.
 */
#ifndef BOOT_UART_H
#define BOOT_UART_H

#include <stdbool.h>
#include <stdint.h>

void boot_uart_init(void);
void boot_uart_deinit(void);
void boot_uart_putc(char c);
void boot_uart_write(const void *data, uint32_t len);
void boot_uart_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void boot_uart_flush(void);

/* Returns true and stores a byte if one arrives within timeout_loops polls. */
bool boot_uart_getc(uint8_t *out, uint32_t timeout_loops);

/* Polled write usable from fault handlers. */
void boot_uart_panic(const char *msg);

#endif /* BOOT_UART_H */
