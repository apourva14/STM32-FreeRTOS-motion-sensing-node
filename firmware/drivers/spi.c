/*
 * spi.c - See spi.h. Registers: RM0390, "Serial peripheral interface" chapter.
 */
#include "spi.h"

#include "gpio.h"

#define SPI_TIMEOUT_LOOPS 100000u

static void spi_pins(GPIO_TypeDef *port, uint32_t sck, uint32_t miso, uint32_t mosi)
{
    gpio_clock_enable(port);
    gpio_set_af(port, sck, 5);
    gpio_set_af(port, miso, 5);
    gpio_set_af(port, mosi, 5);
    gpio_set_speed(port, sck, GPIO_SPEED_FAST);
    gpio_set_speed(port, mosi, GPIO_SPEED_FAST);
}

void spi1_init(void)
{
    spi_pins(GPIOB, 3, 4, 5);
    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;
    (void)RCC->APB2ENR;

    /* CR1, bit by bit:
     *   MSTR      we are the master (we drive SCK)
     *   BR        baud-rate divider /32: 84 MHz / 32 = 2.625 MHz. The IMU
     *             accepts up to 24 MHz; start slow, speed up once it works.
     *   CPOL=1, CPHA=1   SPI mode 3, which the ICM-42688-P supports
     *   SSM, SSI  "software slave management": we drive CS ourselves with a
     *             GPIO, so tell the SPI its own NSS input is always inactive
     *             (otherwise it thinks another master took the bus and
     *             drops out of master mode).
     *   DFF = 0   8-bit frames; LSBFIRST = 0: MSB first.
     * SPE (enable) is set last, once everything else is configured. */
    SPI1->CR1 = SPI_CR1_MSTR | ((uint32_t)SPI_DIV_32 << SPI_CR1_BR_Pos) |
                SPI_CR1_CPOL | SPI_CR1_CPHA | SPI_CR1_SSM | SPI_CR1_SSI;
    SPI1->CR1 |= SPI_CR1_SPE;
}

void spi2_init(void)
{
    /* MISO gets a pull-up: an SD card leaves its data-out line floating
     * when it is not selected, and some cards need the pull-up to start. */
    spi_pins(GPIOB, 13, 14, 15);
    gpio_set_pull(GPIOB, 14, GPIO_PULL_UP);
    RCC->APB1ENR |= RCC_APB1ENR_SPI2EN;
    (void)RCC->APB1ENR;

    /* SD cards use SPI mode 0 (CPOL = 0, CPHA = 0). SPI2 is on APB1
     * (42 MHz): /128 = 328 kHz, below the 400 kHz the SD standard allows
     * during card initialisation. */
    SPI2->CR1 = SPI_CR1_MSTR | ((uint32_t)SPI_DIV_128 << SPI_CR1_BR_Pos) |
                SPI_CR1_SSM | SPI_CR1_SSI;
    SPI2->CR1 |= SPI_CR1_SPE;
}

void spi_set_divider(SPI_TypeDef *spi, spi_div_t div)
{
    /* The divider may only change while SPI is disabled. */
    spi->CR1 &= ~SPI_CR1_SPE;
    spi->CR1 = (spi->CR1 & ~SPI_CR1_BR) | ((uint32_t)div << SPI_CR1_BR_Pos);
    spi->CR1 |= SPI_CR1_SPE;
}

static bool wait_flag_set(SPI_TypeDef *spi, uint32_t flag)
{
    for (uint32_t i = 0; i < SPI_TIMEOUT_LOOPS; i++) {
        if (spi->SR & flag) {
            return true;
        }
    }
    return false;
}

bool spi_transfer(SPI_TypeDef *spi, const uint8_t *tx, uint8_t *rx, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        /* TXE: the transmit buffer can take a byte. */
        if (!wait_flag_set(spi, SPI_SR_TXE)) {
            return false;
        }
        spi->DR = (tx != NULL) ? tx[i] : 0xFFu;

        /* RXNE: the byte that came back while ours went out has arrived.
         * Always read it, even if we don't need it; otherwise the next one
         * overwrites it and the overrun flag (OVR) gets set. */
        if (!wait_flag_set(spi, SPI_SR_RXNE)) {
            return false;
        }
        const uint8_t in = (uint8_t)spi->DR;
        if (rx != NULL) {
            rx[i] = in;
        }
    }

    /* BSY: wait until the last bit has really left before the caller raises
     * chip select. Raising CS too early cuts off the end of the frame. */
    for (uint32_t i = 0; i < SPI_TIMEOUT_LOOPS; i++) {
        if ((spi->SR & SPI_SR_BSY) == 0u) {
            return true;
        }
    }
    return false;
}

uint8_t spi_xfer_byte(SPI_TypeDef *spi, uint8_t out)
{
    uint8_t in = 0xFFu;
    (void)spi_transfer(spi, &out, &in, 1);
    return in;
}
