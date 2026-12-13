/*
 * boot_uart.c - Polled USART2 driver for the bootloader.
 */
#include "boot_uart.h"

#include <stdarg.h>

#include "stm32f4_regs.h"
#include "tinyfmt.h"

#define HSI_HZ   16000000u
#define BAUD     115200u

void boot_uart_init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
    (void)RCC->APB1ENR;

    /* PA2 = USART2_TX, PA3 = USART2_RX: alternate function 7. */
    GPIOA->MODER = (GPIOA->MODER & ~((3u << 4) | (3u << 6))) | (2u << 4) | (2u << 6);
    GPIOA->PUPDR = (GPIOA->PUPDR & ~(3u << 6)) | (1u << 6);   /* pull-up on RX */
    GPIOA->AFR[0] = (GPIOA->AFR[0] & ~((0xFu << 8) | (0xFu << 12))) | (7u << 8) | (7u << 12);

    /* Oversampling by 16: USARTDIV = f_ck / baud, rounded. */
    USART2->BRR = (HSI_HZ + BAUD / 2u) / BAUD;
    USART2->CR1 = USART_CR1_UE | USART_CR1_TE | USART_CR1_RE;
}

void boot_uart_deinit(void)
{
    boot_uart_flush();
    /* Hand the peripheral to the application in its reset state. */
    RCC->APB1RSTR |= RCC_APB1RSTR_USART2RST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_USART2RST;
    RCC->APB1ENR &= ~RCC_APB1ENR_USART2EN;
}

void boot_uart_putc(char c)
{
    while ((USART2->SR & USART_SR_TXE) == 0u) {
    }
    USART2->DR = (uint8_t)c;
}

void boot_uart_write(const void *data, uint32_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    while (len--) {
        boot_uart_putc((char)*p++);
    }
}

void boot_uart_flush(void)
{
    for (uint32_t i = 0; i < 2000000u && (USART2->SR & USART_SR_TC) == 0u; i++) {
    }
}

void boot_uart_printf(const char *fmt, ...)
{
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    int n = tfmt_vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    boot_uart_write(buf, (uint32_t)n);
}

bool boot_uart_getc(uint8_t *out, uint32_t timeout_loops)
{
    for (uint32_t i = 0; i < timeout_loops; i++) {
        const uint32_t sr = USART2->SR;
        if (sr & USART_SR_RXNE) {
            *out = (uint8_t)USART2->DR;
            return true;
        }
        if (sr & USART_SR_ORE) {
            (void)USART2->DR;   /* SR then DR read clears overrun */
        }
    }
    return false;
}

void boot_uart_panic(const char *msg)
{
    while (*msg != '\0') {
        boot_uart_putc(*msg++);
    }
    boot_uart_flush();
}
