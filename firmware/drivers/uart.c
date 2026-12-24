/*
 * uart.c - See uart.h. Registers: RM0390, USART chapter.
 */
#include "uart.h"

#include <stdio.h>

#include "gpio.h"
#include "ringbuf.h"
#include "stm32f4xx.h"

#define UART_IRQ_PRIORITY 7u   /* lower number = more urgent; see docs/rtos_design.md */

static ringbuf_t s_tx;   /* producer: main code       consumer: interrupt */
static ringbuf_t s_rx;   /* producer: interrupt       consumer: main code */
static volatile uint32_t s_rx_dropped;

void uart2_init(uint32_t pclk1_hz, uint32_t baud)
{
    ringbuf_init(&s_tx);
    ringbuf_init(&s_rx);

    /* Pins: PA2 = USART2_TX, PA3 = USART2_RX, both alternate function 7
     * (datasheet, alternate-function table). A pull-up on RX keeps the line
     * at its idle level (high) if nothing is connected. */
    gpio_clock_enable(GPIOA);
    gpio_set_af(GPIOA, 2, 7);
    gpio_set_af(GPIOA, 3, 7);
    gpio_set_pull(GPIOA, 3, GPIO_PULL_UP);

    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
    (void)RCC->APB1ENR;

    /* Baud rate, 16x oversampling: BRR = f_pclk / baud, rounded to nearest.
     * 42 MHz / 115200 = 364.58 -> 365. The top 12 bits of BRR are the
     * integer part and the low 4 bits the fraction in 1/16ths, which is
     * exactly what this one division produces. */
    USART2->BRR = (pclk1_hz + baud / 2u) / baud;

    /* 8 data bits, no parity, 1 stop bit are the reset defaults (CR1.M = 0,
     * CR1.PCE = 0, CR2.STOP = 0). Enable: USART, transmitter, receiver, and
     * the "byte received" interrupt. TXEIE stays off until there is data. */
    USART2->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE;

    NVIC_SetPriority(USART2_IRQn, UART_IRQ_PRIORITY);
    NVIC_EnableIRQ(USART2_IRQn);

    /* printf normally collects text in a buffer and sends it when it sees
     * '\n' or the buffer fills. Turn that off: we already have our own ring
     * buffer, and unbuffered output never gets "stuck" half-way. */
    setvbuf(stdout, NULL, _IONBF, 0);
}

void USART2_IRQHandler(void)
{
    const uint32_t sr = USART2->SR;

    /* Byte received. Reading DR clears RXNE. If ORE (overrun) was set, a byte
     * was lost because we were too slow; reading SR then DR clears it. */
    if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
        const uint8_t b = (uint8_t)USART2->DR;
        if (sr & USART_SR_ORE) {
            s_rx_dropped++;
        }
        if (!ringbuf_push(&s_rx, b)) {
            s_rx_dropped++;            /* RX buffer full: main is not reading */
        }
    }

    /* Ready for the next byte to send (only if we asked for this interrupt). */
    if ((USART2->CR1 & USART_CR1_TXEIE) && (sr & USART_SR_TXE)) {
        uint8_t b;
        if (ringbuf_pop(&s_tx, &b)) {
            USART2->DR = b;            /* writing DR clears TXE */
        } else {
            /* Nothing left: switch the interrupt off, otherwise it would fire
             * again immediately forever (TXE stays set while idle). */
            USART2->CR1 &= ~USART_CR1_TXEIE;
        }
    }
}

void uart2_write(const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    for (size_t i = 0; i < len; i++) {
        while (!ringbuf_push(&s_tx, p[i])) {
            /* Buffer full: make sure the interrupt is draining it, then wait.
             * (Only safe because main code is the single producer.) */
            USART2->CR1 |= USART_CR1_TXEIE;
        }
        /* Kick the transmitter. This read-modify-write races with the
         * interrupt clearing TXEIE, but harmlessly: the worst case is one
         * extra interrupt that finds the buffer empty and clears it again. */
        USART2->CR1 |= USART_CR1_TXEIE;
    }
}

void uart2_write_polled(const char *s)
{
    USART2->CR1 &= ~USART_CR1_TXEIE;   /* the interrupt must not interfere */
    for (; *s != '\0'; s++) {
        while ((USART2->SR & USART_SR_TXE) == 0u) {
        }
        USART2->DR = (uint8_t)*s;
    }
    while ((USART2->SR & USART_SR_TC) == 0u) {   /* last byte fully sent */
    }
}

bool uart2_read_byte(uint8_t *b)
{
    return ringbuf_pop(&s_rx, b);
}

uint32_t uart2_rx_dropped(void)
{
    return s_rx_dropped;
}

/*
 * Retarget printf: the C library (newlib) turns printf() into a call to
 * _write() with the formatted characters. We send them to USART2.
 * Terminals expect "\r\n" at the end of a line, so '\n' becomes "\r\n".
 */
int _write(int fd, char *ptr, int len);

int _write(int fd, char *ptr, int len)
{
    (void)fd;   /* stdout and stderr both go to the UART */
    for (int i = 0; i < len; i++) {
        if (ptr[i] == '\n') {
            uart2_write("\r", 1);
        }
        uart2_write(&ptr[i], 1);
    }
    return len;
}
