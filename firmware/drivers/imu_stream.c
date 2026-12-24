/*
 * imu_stream.c - See imu_stream.h.
 */
#include "imu_stream.h"

#include <string.h>

#include "dma.h"
#include "exti.h"
#include "gpio.h"
#include "timebase.h"
#include "stm32f4xx.h"

/* INT1 from the IMU */
#define INT_PORT GPIOC
#define INT_PIN  7u

/* Debug pins for timing measurements */
#define DBG_PORT     GPIOC
#define DBG_EXTI_PIN 8u
#define DBG_DMA_PIN  9u

/* SPI1 DMA mapping (dma.h explains where these come from) */
#define RX_STREAM 0u
#define TX_STREAM 3u
#define SPI1_DMA_CHANNEL 3u

/* Interrupt priorities: lower number = more urgent. The DMA-complete handler
 * is the most urgent because CS stays low until it runs. Both are more
 * urgent than the UART (7) and FreeRTOS's own tick and task switch (15).
 * The DMA handler calls FreeRTOS (through the callback), so it must not be
 * more urgent than configMAX_SYSCALL_INTERRUPT_PRIORITY (5): see
 * app/FreeRTOSConfig.h and docs/rtos_design.md. */
#define PRIO_DMA  5u
#define PRIO_EXTI 6u

#define XFER_LEN (1u + ICM_DATA_LEN)   /* address byte + 14 data bytes */

/* What we send: the burst-read command, then 14 dummy bytes that only
 * generate the clock for the IMU's answer. Never changes. */
static uint8_t s_tx[XFER_LEN] = { ICM_REG_TEMP_DATA1 | ICM_SPI_READ };

/* Two receive buffers. The DMA writes into s_rx[s_fill]. When it finishes,
 * that buffer becomes "the latest" and the DMA moves to the other one. */
static uint8_t s_rx[2][XFER_LEN];
static volatile uint8_t s_fill;          /* buffer the DMA is filling   */
static volatile int8_t s_latest = -1;    /* last complete one; -1: none */
static uint32_t s_t_us[2];               /* time stamp of each buffer   */
static volatile uint32_t s_t_edge;       /* time of the data-ready edge */
static imu_stream_callback_t s_callback;
static volatile bool s_busy;             /* a transfer is in progress   */

static volatile uint32_t s_samples;
static volatile uint32_t s_missed;
static volatile uint32_t s_errors;

void imu_stream_start(imu_stream_callback_t callback)
{
    s_callback = callback;

    /* Debug pins: plain outputs, fast edges for clean analyzer captures. */
    gpio_clock_enable(DBG_PORT);
    gpio_init_output(DBG_PORT, DBG_EXTI_PIN, false);
    gpio_init_output(DBG_PORT, DBG_DMA_PIN, false);
    gpio_set_speed(DBG_PORT, DBG_EXTI_PIN, GPIO_SPEED_HIGH);
    gpio_set_speed(DBG_PORT, DBG_DMA_PIN, GPIO_SPEED_HIGH);

    /* DMA2 stream 0: SPI1->DR into s_rx, interrupt when done.
     * DMA2 stream 3: s_tx into SPI1->DR, no interrupt (RX finishes last).
     * RX gets the higher priority: if a received byte is not collected
     * before the next one arrives, it is lost (overrun). */
    dma_stream_init(DMA2, RX_STREAM, SPI1_DMA_CHANNEL, DMA_DIR_PERIPH_TO_MEM,
                    &SPI1->DR, 3u, true);
    dma_stream_init(DMA2, TX_STREAM, SPI1_DMA_CHANNEL, DMA_DIR_MEM_TO_PERIPH,
                    &SPI1->DR, 2u, false);

    NVIC_SetPriority(DMA2_Stream0_IRQn, PRIO_DMA);
    NVIC_EnableIRQ(DMA2_Stream0_IRQn);

    /* Last: start listening to INT1. From now on samples flow by themselves. */
    exti_init_rising(INT_PORT, INT_PIN);
    NVIC_SetPriority(EXTI9_5_IRQn, PRIO_EXTI);
    NVIC_EnableIRQ(EXTI9_5_IRQn);
}

/* PC7 went high: the IMU has a new sample. Start reading it. */
void EXTI9_5_IRQHandler(void)
{
    gpio_toggle(DBG_PORT, DBG_EXTI_PIN);

    if (!exti_is_pending(INT_PIN)) {
        return;   /* one of lines 5, 6, 8, 9: not ours */
    }
    exti_clear_pending(INT_PIN);

    if (s_busy) {
        /* The previous transfer has not finished. At 1 kHz and 2.6 MHz
         * SPI this should never happen; if it does, the count shows it. */
        s_missed++;
        return;
    }
    s_busy = true;
    s_t_edge = timebase_us();   /* when the IMU said "new sample" */

    icm42688_cs_low();

    /* Order recommended by the reference manual (SPI chapter, "Communication
     * using DMA"): enable RX DMA requests in the SPI, start both streams,
     * then enable TX DMA requests. The first TX request (TXE is already 1)
     * starts the clock; every received byte then requests the RX stream. */
    dma_clear_flags(DMA2, RX_STREAM, DMA_FLAG_ALL);
    dma_clear_flags(DMA2, TX_STREAM, DMA_FLAG_ALL);
    SPI1->CR2 |= SPI_CR2_RXDMAEN;
    dma_stream_start(DMA2, RX_STREAM, s_rx[s_fill], XFER_LEN);
    dma_stream_start(DMA2, TX_STREAM, s_tx, XFER_LEN);
    SPI1->CR2 |= SPI_CR2_TXDMAEN;
}

/* DMA2 stream 0 (SPI1 RX) finished: all 15 bytes are in s_rx[s_fill]. */
void DMA2_Stream0_IRQHandler(void)
{
    const uint32_t flags = dma_flags(DMA2, RX_STREAM);
    dma_clear_flags(DMA2, RX_STREAM, DMA_FLAG_ALL);
    dma_clear_flags(DMA2, TX_STREAM, DMA_FLAG_ALL);

    /* The last byte has been received, so the clock has stopped: safe to
     * end the SPI transaction. */
    icm42688_cs_high();

    /* Hand SPI1 back: no more DMA requests, both streams off (the hardware
     * already switched them off at completion; this makes sure). */
    SPI1->CR2 &= ~(SPI_CR2_RXDMAEN | SPI_CR2_TXDMAEN);
    DMA2_Stream0->CR &= ~DMA_SxCR_EN;
    DMA2_Stream3->CR &= ~DMA_SxCR_EN;

    if (flags & DMA_FLAG_TEIF) {
        s_errors++;
    } else if (flags & DMA_FLAG_TCIF) {
        /* Publish the buffer just filled and switch to the other one. */
        s_t_us[s_fill] = s_t_edge;
        s_latest = (int8_t)s_fill;
        s_fill ^= 1u;
        s_samples++;
    }
    s_busy = false;

    gpio_toggle(DBG_PORT, DBG_DMA_PIN);

    if (s_callback != NULL && (flags & DMA_FLAG_TCIF)) {
        s_callback();
    }
}

bool imu_stream_latest(uint8_t raw[ICM_DATA_LEN], uint32_t *t_us)
{
    /* Copy with interrupts briefly masked, so the DMA-complete handler cannot
     * switch buffers in the middle of the copy. The DMA itself keeps
     * running: it writes the OTHER buffer. The copy takes well under 1 us. */
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    const int8_t latest = s_latest;
    if (latest >= 0) {
        memcpy(raw, &s_rx[latest][1], ICM_DATA_LEN);   /* [0]: byte received during the address */
        if (t_us != NULL) {
            *t_us = s_t_us[latest];
        }
    }
    __set_PRIMASK(primask);
    return latest >= 0;
}

uint32_t imu_stream_samples(void)
{
    return s_samples;
}

uint32_t imu_stream_missed(void)
{
    return s_missed;
}

uint32_t imu_stream_errors(void)
{
    return s_errors;
}
