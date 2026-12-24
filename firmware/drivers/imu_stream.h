/*
 * imu_stream.h - Read every IMU sample (1000 per second) with interrupts and
 * DMA, so the CPU does almost nothing per sample.
 *
 * What happens for each sample:
 *
 *   IMU has a new sample
 *     -> its INT1 pin goes high
 *     -> PC7 rising edge -> EXTI line 7 -> EXTI9_5_IRQHandler:
 *          CS low, start two DMA streams (SPI1 TX and RX)
 *     -> DMA feeds 15 bytes to SPI1 and stores the 15 bytes received,
 *        with no CPU involvement
 *     -> DMA2 stream 0 (RX) "transfer complete" -> DMA2_Stream0_IRQHandler:
 *          CS high, publish the buffer, count the sample
 *
 * Two buffers ("double buffering"): DMA fills one while the main loop may
 * read the other, so main never sees a half-written sample.
 *
 * Debug pins for the logic analyzer (see docs/measurements.md):
 *   PC8 toggles at the start of the EXTI handler
 *   PC9 toggles when the DMA transfer has completed
 *
 * Phase 2: when a sample is complete, the DMA interrupt calls a function you
 * give to imu_stream_start() (the "callback"). The firmware uses it to wake
 * the FreeRTOS sensor task. This driver itself knows nothing about FreeRTOS.
 * Each sample also gets a time stamp (microseconds, drivers/timebase.h),
 * taken at the moment the data-ready edge arrived.
 *
 * Call icm42688_init() first. Once streaming has started, do NOT use the
 * polled icm42688_read_reg()/read_sample() any more: the DMA owns SPI1.
 */
#ifndef IMU_STREAM_H
#define IMU_STREAM_H

#include <stdbool.h>
#include <stdint.h>

#include "icm42688.h"

/* Called from the DMA "transfer complete" interrupt, so it must be short
 * and may only use interrupt-safe functions (in FreeRTOS: ...FromISR). */
typedef void (*imu_stream_callback_t)(void);

/* Start streaming. callback may be NULL. */
void imu_stream_start(imu_stream_callback_t callback);

/* Copy the newest complete sample (the 14 raw data bytes) and its time
 * stamp (t_us may be NULL). Returns false until the first sample arrived. */
bool imu_stream_latest(uint8_t raw[ICM_DATA_LEN], uint32_t *t_us);

/* Counters, for checking the stream is healthy. */
uint32_t imu_stream_samples(void);  /* completed transfers                    */
uint32_t imu_stream_missed(void);   /* data-ready while a transfer was running */
uint32_t imu_stream_errors(void);   /* DMA transfer errors                     */

#endif /* IMU_STREAM_H */
