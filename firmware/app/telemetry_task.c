/*
 * telemetry_task.c - Sends binary frames to your Mac, 100 times a second.
 *
 * Every 10 ms:
 *   - any text messages waiting in g_text_queue go out as TEXT frames,
 *   - the newest orientation goes out as a STATE frame.
 * Every second it also sends a STATUS frame: sample rates, error counters,
 * timing (latency and jitter), CPU load, free heap and free stack.
 *
 * The frame format is in lib/telemetry.h and docs/telemetry.md; the decoder
 * on the Mac is host/telemetry.py. This is the ONLY task that writes to the
 * UART: the UART's send buffer (lib/ringbuf.c) only works with one writer.
 *
 * Bandwidth check, 115200 baud = 11520 bytes/s:
 *   STATE frame = 7 header + 40 payload + 2 CRC + 1 COBS + 1 zero = 51 bytes
 *   51 bytes x 100/s = 5100 bytes/s, about 44% of the link. STATUS adds
 *   ~85 bytes once a second. Plenty of room left.
 */
#include <string.h>

#include "app.h"
#include "imu_stream.h"
#include "telemetry.h"
#include "timebase.h"
#include "uart.h"

#define TELEMETRY_PERIOD_TICKS  (configTICK_RATE_HZ / TELEMETRY_HZ)   /* 20 */

static uint16_t s_seq;   /* +1 for every frame sent */
static uint8_t s_wire[TLM_MAX_WIRE];

static void send_frame(uint8_t type, uint32_t t_us, const uint8_t *payload, size_t len)
{
    const size_t n = tlm_build(type, s_seq, t_us, payload, len, s_wire);
    if (n > 0u) {
        uart2_write(s_wire, n);
        s_seq++;
    }
}

static void send_text(const char *msg)
{
    /* The text plus a '\n', so the frame also reads well in a plain
     * terminal (and the Renode tests can look for the line). */
    uint8_t buf[APP_TEXT_MAX + 1u];
    size_t len = strnlen(msg, APP_TEXT_MAX - 1u);
    memcpy(buf, msg, len);
    buf[len++] = '\n';
    send_frame(TLM_TYPE_TEXT, timebase_us(), buf, len);
}

static void send_state(void)
{
    nav_state_t st;
    nav_state_get(&st);
    if (!st.valid) {
        return;   /* fusion has not run yet */
    }
    uint8_t buf[40];
    uint8_t *p = buf;
    for (int i = 0; i < 4; i++) {
        p = tlm_put_f32(p, st.q[i]);
    }
    for (int i = 0; i < 3; i++) {
        p = tlm_put_f32(p, st.accel_g[i]);
    }
    for (int i = 0; i < 3; i++) {
        p = tlm_put_f32(p, st.gyro_dps[i]);
    }
    send_frame(TLM_TYPE_STATE, st.t_us, buf, (size_t)(p - buf));
}

/* Values that do not fit in 16 bits are shown as 65535. */
static uint16_t sat16(uint32_t v)
{
    return (v > 0xFFFFu) ? 0xFFFFu : (uint16_t)v;
}

static uint8_t *put_stats(uint8_t *p, const period_stats_t *s)
{
    p = tlm_put_u16(p, (s->count != 0u) ? sat16(s->min_us) : 0u);
    p = tlm_put_u16(p, sat16(period_stats_mean(s)));
    p = tlm_put_u16(p, sat16(s->max_us));
    return p;
}

/* Free stack of a task, in bytes. The "high water mark" is the smallest
 * amount of free stack the task has ever had: if it gets near 0, the
 * stack is too small. */
static uint16_t stack_free(TaskHandle_t t)
{
    if (t == NULL) {
        return 0;
    }
    return sat16(uxTaskGetStackHighWaterMark(t) * sizeof(StackType_t));
}

/* Once per second. Field order = docs/telemetry.md = host/telemetry.py. */
static void send_status(uint32_t samples_per_s, uint32_t fusion_per_s, uint16_t cpu_permille)
{
    app_timing_t tm;
    app_take_timing(&tm);

    uint8_t buf[TLM_MAX_PAYLOAD];
    uint8_t *p = buf;
    p = tlm_put_u16(p, sat16(samples_per_s));        /* should be 1000 */
    p = tlm_put_u16(p, sat16(fusion_per_s));         /* should be 400  */
    p = tlm_put_u32(p, imu_stream_missed());
    p = tlm_put_u32(p, imu_stream_errors());
    p = tlm_put_u32(p, g_cnt.sensor_overruns);
    p = tlm_put_u32(p, g_cnt.sensor_timeouts);
    p = tlm_put_u32(p, g_cnt.queue_drops);
    p = tlm_put_u32(p, g_cnt.log_drops);
    p = tlm_put_u32(p, g_cnt.fusion_empty);
    p = tlm_put_u32(p, g_cnt.sd_blocks);
    p = tlm_put_u32(p, g_cnt.sd_errors);
    p = tlm_put_u8(p, (uint8_t)((g_cnt.imu_ok ? 1u : 0u) | (g_cnt.sd_ok ? 2u : 0u)));
    p = tlm_put_u8(p, 0u);                           /* reserved */
    p = tlm_put_u16(p, cpu_permille);                /* 1000 = 100% busy */
    p = tlm_put_u32(p, (uint32_t)xPortGetMinimumEverFreeHeapSize());
    p = put_stats(p, &tm.sensor_latency);            /* min, mean, max (us) */
    p = put_stats(p, &tm.sensor_period);
    p = put_stats(p, &tm.fusion_period);
    p = tlm_put_u16(p, stack_free(g_sensor_task));
    p = tlm_put_u16(p, stack_free(g_fusion_task));
    p = tlm_put_u16(p, stack_free(g_telemetry_task));
    p = tlm_put_u16(p, stack_free(g_logger_task));
    send_frame(TLM_TYPE_STATUS, timebase_us(), buf, (size_t)(p - buf));
}

void telemetry_task(void *arg)
{
    (void)arg;

    uint32_t cycles = 0;
    uint32_t last_samples = g_cnt.samples;
    uint32_t last_fusion = g_cnt.fusion_runs;
    /* CPU load: FreeRTOS adds up how long each task has run, using our
     * microsecond counter (app_runtime_counter). Whatever time the IDLE task
     * got was free; the rest was used. */
    uint32_t last_idle = ulTaskGetIdleRunTimeCounter();
    uint32_t last_us = timebase_us();

    TickType_t last_wake = xTaskGetTickCount();
    for (;;) {
        xTaskDelayUntil(&last_wake, TELEMETRY_PERIOD_TICKS);

        char msg[APP_TEXT_MAX];
        while (xQueueReceive(g_text_queue, msg, 0) == pdTRUE) {
            msg[APP_TEXT_MAX - 1u] = '\0';
            send_text(msg);
        }

        send_state();

        if (++cycles >= TELEMETRY_HZ) {
            cycles = 0;
            const uint32_t samples = g_cnt.samples;
            const uint32_t fusion = g_cnt.fusion_runs;
            const uint32_t idle = ulTaskGetIdleRunTimeCounter();
            const uint32_t now_us = timebase_us();

            const uint32_t total = now_us - last_us;
            const uint32_t idle_used = idle - last_idle;
            uint16_t cpu = 0;
            if (total > 0u && idle_used <= total) {
                cpu = (uint16_t)(1000u - (uint32_t)(((uint64_t)idle_used * 1000u) / total));
            }

            send_status(samples - last_samples, fusion - last_fusion, cpu);

            last_samples = samples;
            last_fusion = fusion;
            last_idle = idle;
            last_us = now_us;
        }
    }
}
