/*
 * sensor_task.c - Highest-priority task: handles every IMU sample.
 *
 * The data arrives by DMA (drivers/imu_stream.c, unchanged from Phase 1).
 * When a transfer completes, the DMA interrupt calls on_sample_ready(),
 * which sends this task a "task notification": the lightest way for an
 * interrupt to wake one particular task. The task then:
 *   1. measures how long it took to start (latency) and its period (jitter),
 *   2. converts the raw bytes to g and deg/s,
 *   3. passes the sample to the fusion task through a queue,
 *   4. hands the raw numbers to the logger.
 *
 * Why do this in a task and not in the interrupt? Interrupts should be
 * short: while one runs, lower-priority interrupts wait. A task can be
 * as long as it needs and is still scheduled before everything else,
 * because it has the highest priority.
 */
#include "app.h"
#include "icm42688.h"
#include "imu_stream.h"
#include "timebase.h"

/* Runs inside the DMA interrupt (priority 5, allowed to call FromISR). */
static void on_sample_ready(void)
{
    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(g_sensor_task, &woken);
    /* If the sensor task has a higher priority than the task that was
     * interrupted (it always does), switch to it right when the interrupt
     * ends instead of at the next tick. */
    portYIELD_FROM_ISR(woken);
}

static int16_t be16(const uint8_t *p)
{
    return (int16_t)(((uint16_t)p[0] << 8) | p[1]);
}

void sensor_task(void *arg)
{
    (void)arg;

    /* Set up the IMU here rather than in main: delays inside a task are
     * fine, and messages can already go out through app_log(). */
    uint8_t who = 0;
    if (icm42688_init(&who) != ICM_OK) {
        app_log("imu: NOT found (WHO_AM_I = 0x%02X, expected 0x%02X)", who, ICM_WHO_AM_I_VALUE);
        vTaskSuspend(NULL);   /* nothing to do without an IMU */
    }
    app_log("imu: ICM-42688-P found (WHO_AM_I = 0x%02X)", who);

    imu_stream_start(on_sample_ready);
    g_cnt.imu_ok = true;
    app_log("imu: streaming with EXTI (PC7) + DMA2");

    uint32_t last_wake_us = 0;
    for (;;) {
        /* Sleep until notified. The count tells how many notifications
         * arrived: more than 1 means we were too slow and samples were
         * overwritten in the meantime. Timeout 20 ms: the IMU stopped. */
        const uint32_t pending = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(20));
        if (pending == 0u) {
            g_cnt.sensor_timeouts++;
            continue;
        }
        if (pending > 1u) {
            g_cnt.sensor_overruns += pending - 1u;
        }
        const uint32_t now_us = timebase_us();

        uint8_t raw[ICM_DATA_LEN];
        uint32_t t_us = 0;
        if (!imu_stream_latest(raw, &t_us)) {
            continue;
        }

        /* Timing: data-ready edge -> here, and wake-up to wake-up. */
        app_timing_add_sensor(now_us - t_us, (last_wake_us != 0u) ? now_us - last_wake_us : 0u);
        last_wake_us = now_us;

        /* To fusion: physical units. */
        icm42688_sample_t s;
        icm42688_convert(raw, &s);
        imu_sample_t out = { .t_us = t_us };
        for (int i = 0; i < 3; i++) {
            out.accel_g[i] = s.accel_g[i];
            out.gyro_dps[i] = s.gyro_dps[i];
        }
        /* Timeout 0: never wait. If fusion is so far behind that 16
         * samples are queued, dropping one is better than blocking here. */
        if (xQueueSend(g_sample_queue, &out, 0) != pdTRUE) {
            g_cnt.queue_drops++;
        }

        /* To the logger: raw counts (smaller, and nothing is lost by
         * rounding). raw[0..1] is temperature, raw[2..13] accel + gyro. */
        int16_t counts[6];
        for (int i = 0; i < 6; i++) {
            counts[i] = be16(&raw[2 + 2 * i]);
        }
        logger_put_sample(t_us, counts);

        g_cnt.samples++;
    }
}
