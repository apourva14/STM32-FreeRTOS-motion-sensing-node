/*
 * dma.c - See dma.h. RM0390 chapter "DMA controller (DMA)".
 */
#include "dma.h"

/* Each stream's registers (CR, NDTR, PAR, M0AR, ...) are 0x18 bytes apart,
 * starting 0x10 bytes after the controller's base address. */
static DMA_Stream_TypeDef *stream_regs(DMA_TypeDef *dma, uint32_t stream_index)
{
    return (DMA_Stream_TypeDef *)((uint32_t)dma + 0x10u + 0x18u * stream_index);
}

/* The flags of all 8 streams are packed into two registers: streams 0-3 in
 * LISR/LIFCR ("low"), streams 4-7 in HISR/HIFCR ("high"). Inside each, the
 * four streams start at bit 0, 6, 16 and 22. */
static uint32_t flag_shift(uint32_t stream_index)
{
    static const uint8_t shift[4] = { 0u, 6u, 16u, 22u };
    return shift[stream_index % 4u];
}

uint32_t dma_flags(DMA_TypeDef *dma, uint32_t stream_index)
{
    const uint32_t isr = (stream_index < 4u) ? dma->LISR : dma->HISR;
    return (isr >> flag_shift(stream_index)) & DMA_FLAG_ALL;
}

void dma_clear_flags(DMA_TypeDef *dma, uint32_t stream_index, uint32_t flags)
{
    /* Writing 1 to a bit of the "flag clear register" clears that flag. */
    const uint32_t bits = (flags & DMA_FLAG_ALL) << flag_shift(stream_index);
    if (stream_index < 4u) {
        dma->LIFCR = bits;
    } else {
        dma->HIFCR = bits;
    }
}

void dma_stream_stop(DMA_TypeDef *dma, uint32_t stream_index)
{
    DMA_Stream_TypeDef *s = stream_regs(dma, stream_index);
    s->CR &= ~DMA_SxCR_EN;
    /* EN stays 1 until the stream has finished its current item; the
     * reference manual says to wait for it before touching the setup. */
    while (s->CR & DMA_SxCR_EN) {
    }
}

void dma_stream_init(DMA_TypeDef *dma, uint32_t stream_index, uint32_t channel,
                     dma_dir_t dir, volatile void *periph_reg, uint32_t priority,
                     bool tc_interrupt)
{
    RCC->AHB1ENR |= (dma == DMA2) ? RCC_AHB1ENR_DMA2EN : RCC_AHB1ENR_DMA1EN;
    (void)RCC->AHB1ENR;

    /* A stream's settings can only be changed while it is off. */
    dma_stream_stop(dma, stream_index);
    dma_clear_flags(dma, stream_index, DMA_FLAG_ALL);

    DMA_Stream_TypeDef *s = stream_regs(dma, stream_index);
    s->PAR = (uint32_t)periph_reg;
    s->FCR = 0;   /* "direct mode": no FIFO, each request moves one byte */

    /* CR:
     *   CHSEL  which peripheral request this stream answers
     *   PL     priority among streams
     *   MINC   memory address +1 after each byte (walk through the buffer);
     *          the peripheral address stays fixed (always SPI1->DR)
     *   DIR    direction
     *   MSIZE = PSIZE = 0: bytes
     *   TCIE   interrupt on transfer complete; TEIE interrupt on error */
    uint32_t cr = (channel << DMA_SxCR_CHSEL_Pos) |
                  ((priority & 3u) << DMA_SxCR_PL_Pos) |
                  DMA_SxCR_MINC |
                  ((uint32_t)dir << DMA_SxCR_DIR_Pos);
    if (tc_interrupt) {
        cr |= DMA_SxCR_TCIE | DMA_SxCR_TEIE;
    }
    s->CR = cr;
}

void dma_stream_start(DMA_TypeDef *dma, uint32_t stream_index, volatile void *mem,
                      uint16_t count)
{
    DMA_Stream_TypeDef *s = stream_regs(dma, stream_index);
    s->M0AR = (uint32_t)mem;
    s->NDTR = count;   /* counts down to 0; reload it for every transfer */
    s->CR |= DMA_SxCR_EN;
}
