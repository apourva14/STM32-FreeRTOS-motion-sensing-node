/*
 * spi.c - See spi.h. Registers: RM0390, "Serial peripheral interface" chapter.
 */
#include "spi.h"

#include "gpio.h"
#include "stm32f4xx.h"

#define SPI_TIMEOUT_LOOPS 100000u

void spi1_init(void)
{
    gpio_clock_enable(GPIOB);
    gpio_set_af(GPIOB, 3, 5);                  /* SCK  */
    gpio_set_af(GPIOB, 4, 5);                  /* MISO */
    gpio_set_af(GPIOB, 5, 5);                  /* MOSI */
    gpio_set_speed(GPIOB, 3, GPIO_SPEED_FAST);
    gpio_set_speed(GPIOB, 5, GPIO_SPEED_FAST);

    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;
    (void)RCC->APB2ENR;

    /* CR1, bit by bit:
     *   MSTR      we are the master (we drive SCK)
     *   BR = 100  baud-rate divider /32: 84 MHz / 32 = 2.625 MHz. The IMU
     *             accepts up to 24 MHz; start slow, speed up once it works.
     *   CPOL=1, CPHA=1   SPI mode 3, which the ICM-42688-P supports
     *   SSM, SSI  "software slave management": we drive CS ourselves with a
     *             GPIO, so tell the SPI its own NSS input is always inactive
     *             (otherwise it thinks another master took the bus and
     *             drops out of master mode).
     *   DFF = 0   8-bit frames; LSBFIRST = 0: MSB first.
     * SPE (enable) is set last, once everything else is configured. */
    SPI1->CR1 = SPI_CR1_MSTR | SPI_CR1_BR_2 | SPI_CR1_CPOL | SPI_CR1_CPHA |
                SPI_CR1_SSM | SPI_CR1_SSI;
    SPI1->CR1 |= SPI_CR1_SPE;
}

static bool wait_flag_set(uint32_t flag)
{
    for (uint32_t i = 0; i < SPI_TIMEOUT_LOOPS; i++) {
        if (SPI1->SR & flag) {
            return true;
        }
    }
    return false;
}

bool spi1_transfer(const uint8_t *tx, uint8_t *rx, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        /* TXE: the transmit buffer can take a byte. */
        if (!wait_flag_set(SPI_SR_TXE)) {
            return false;
        }
        SPI1->DR = (tx != NULL) ? tx[i] : 0x00u;

        /* RXNE: the byte that came back while ours went out has arrived.
         * Always read it, even if we don't need it; otherwise the next one
         * overwrites it and the overrun flag (OVR) gets set. */
        if (!wait_flag_set(SPI_SR_RXNE)) {
            return false;
        }
        const uint8_t in = (uint8_t)SPI1->DR;
        if (rx != NULL) {
            rx[i] = in;
        }
    }

    /* BSY: wait until the last bit has really left before the caller raises
     * chip select. Raising CS too early cuts off the end of the frame. */
    for (uint32_t i = 0; i < SPI_TIMEOUT_LOOPS; i++) {
        if ((SPI1->SR & SPI_SR_BSY) == 0u) {
            return true;
        }
    }
    return false;
}
