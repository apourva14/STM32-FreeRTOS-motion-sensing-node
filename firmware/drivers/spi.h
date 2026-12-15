/*
 * spi.h - SPI1 as a master, polled (one byte at a time, CPU waits).
 *
 * SPI in one paragraph: the master drives the clock (SCK). On every clock
 * pulse one bit goes out on MOSI and, at the same time, one bit comes in on
 * MISO. So sending a byte ALWAYS receives a byte too ("full duplex"). To
 * read from a device you send something (usually 0x00, a "dummy" byte) just
 * to generate the clock for its reply. A separate chip-select (CS) line,
 * active low, tells one device "you are being talked to".
 *
 * Pins (alternate function 5): PB3 = SCK, PB4 = MISO, PB5 = MOSI.
 * Chip select is NOT handled here: it is a plain GPIO that the device driver
 * (icm42688.c) drives, because only it knows where a transaction begins and
 * ends.
 *
 * Settings: mode 3 (clock idles high, data sampled on the rising edge),
 * 8-bit frames, MSB first, SCK = PCLK2 / 32 = 2.625 MHz.
 */
#ifndef SPI_H
#define SPI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void spi1_init(void);

/* Send len bytes from tx and store the len bytes received in rx.
 * tx may be NULL (sends 0x00), rx may be NULL (received bytes discarded).
 * Returns false if the hardware stopped responding (timeout). */
bool spi1_transfer(const uint8_t *tx, uint8_t *rx, size_t len);

#endif /* SPI_H */
