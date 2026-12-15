/*
 * dma.h - Small helpers for the STM32F4 DMA controllers (DMA1, DMA2).
 *
 * DMA ("direct memory access") copies data between a peripheral and memory
 * without the CPU. Each controller has 8 "streams" (independent copy
 * engines). Each stream has 8 "channels", which select WHICH peripheral's
 * request signal it listens to. The fixed mapping is in RM0390, DMA chapter,
 * "DMA2 request mapping" table. For SPI1:
 *     SPI1_RX -> DMA2 stream 0, channel 3
 *     SPI1_TX -> DMA2 stream 3, channel 3
 *
 * One transfer: set the addresses and the number of items (NDTR), set EN.
 * When NDTR reaches 0 the stream sets its "transfer complete" flag (TCIF),
 * raises an interrupt if TCIE is set, and switches itself off (EN = 0).
 */
#ifndef DMA_H
#define DMA_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32f4xx.h"

typedef enum {
    DMA_DIR_PERIPH_TO_MEM = 0,   /* e.g. SPI data register -> RAM buffer */
    DMA_DIR_MEM_TO_PERIPH = 1,   /* e.g. RAM buffer -> SPI data register */
} dma_dir_t;

/* Status flags of one stream, as returned by dma_flags(). Same bit order
 * for every stream once shifted into place. */
#define DMA_FLAG_FEIF  (1u << 0)   /* FIFO error (ignored in direct mode)   */
#define DMA_FLAG_DMEIF (1u << 2)   /* direct mode error                     */
#define DMA_FLAG_TEIF  (1u << 3)   /* transfer error (bad address, ...)     */
#define DMA_FLAG_HTIF  (1u << 4)   /* half transfer                         */
#define DMA_FLAG_TCIF  (1u << 5)   /* transfer complete                     */
#define DMA_FLAG_ALL   (DMA_FLAG_FEIF | DMA_FLAG_DMEIF | DMA_FLAG_TEIF | \
                        DMA_FLAG_HTIF | DMA_FLAG_TCIF)

/* Configure a stream for byte transfers between one fixed peripheral
 * register and a memory buffer (memory address increments).
 *   stream_index  0..7 (used to find the stream's flag bits)
 *   priority      0 = low .. 3 = very high, when streams compete
 *   tc_interrupt  raise an interrupt on transfer complete
 * The stream is left disabled. */
void dma_stream_init(DMA_TypeDef *dma, uint32_t stream_index, uint32_t channel,
                     dma_dir_t dir, volatile void *periph_reg, uint32_t priority,
                     bool tc_interrupt);

/* Start one transfer of `count` bytes to/from `mem`. */
void dma_stream_start(DMA_TypeDef *dma, uint32_t stream_index, volatile void *mem,
                      uint16_t count);

/* Switch a stream off and wait until the hardware agrees. */
void dma_stream_stop(DMA_TypeDef *dma, uint32_t stream_index);

/* Read / clear the 6 status flags of one stream (DMA_FLAG_*). */
uint32_t dma_flags(DMA_TypeDef *dma, uint32_t stream_index);
void dma_clear_flags(DMA_TypeDef *dma, uint32_t stream_index, uint32_t flags);

#endif /* DMA_H */
