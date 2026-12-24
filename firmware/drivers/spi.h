/*
 * spi.h - SPI master, polled (one byte at a time, CPU waits).
 *
 * SPI in one paragraph: the master drives the clock (SCK). On every clock
 * pulse one bit goes out on MOSI and, at the same time, one bit comes in on
 * MISO. So sending a byte ALWAYS receives a byte too ("full duplex"). To
 * read from a device you send something (usually 0x00 or 0xFF, a "dummy"
 * byte) just to generate the clock for its reply. A separate chip-select
 * (CS) line, active low, tells one device "you are being talked to".
 *
 * Two buses are used, each with its own device:
 *   SPI1  PB3 SCK, PB4 MISO, PB5 MOSI (AF5)    -> ICM-42688-P IMU
 *         mode 3, 84 MHz / 32 = 2.625 MHz
 *   SPI2  PB13 SCK, PB14 MISO, PB15 MOSI (AF5) -> microSD card
 *         mode 0; 42 MHz / 128 = 328 kHz while the card starts up (must be
 *         below 400 kHz), then 42 MHz / 8 = 5.25 MHz
 *
 * Chip select is NOT handled here: it is a plain GPIO that each device
 * driver drives, because only it knows where a transaction begins and ends.
 */
#ifndef SPI_H
#define SPI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "stm32f4xx.h"

/* Baud-rate divider: SCK = bus clock / 2^(n+1), n = 0..7 (the CR1 BR field). */
typedef enum {
    SPI_DIV_2 = 0, SPI_DIV_4, SPI_DIV_8, SPI_DIV_16,
    SPI_DIV_32, SPI_DIV_64, SPI_DIV_128, SPI_DIV_256,
} spi_div_t;

void spi1_init(void);   /* IMU bus, see above */
void spi2_init(void);   /* SD bus, starts at the slow speed */

/* Change the clock divider (used to speed SPI2 up after SD start-up). */
void spi_set_divider(SPI_TypeDef *spi, spi_div_t div);

/* Send len bytes from tx and store the len bytes received in rx.
 * tx may be NULL (sends 0xFF), rx may be NULL (received bytes discarded).
 * Returns false if the hardware stopped responding (timeout). */
bool spi_transfer(SPI_TypeDef *spi, const uint8_t *tx, uint8_t *rx, size_t len);

/* One byte out, one byte back. */
uint8_t spi_xfer_byte(SPI_TypeDef *spi, uint8_t out);

/* Step 4's name for the IMU bus, kept so icm42688.c reads naturally. */
static inline bool spi1_transfer(const uint8_t *tx, uint8_t *rx, size_t len)
{
    return spi_transfer(SPI1, tx, rx, len);
}

#endif /* SPI_H */
