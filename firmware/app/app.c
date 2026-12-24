/*
 * app.c - Shared state between tasks: see app.h for the rules.
 */
#include "app.h"

#include <stdarg.h>
#include <stdio.h>

#include "semphr.h"
#include "timebase.h"

app_counters_t g_cnt;
QueueHandle_t g_sample_queue;
QueueHandle_t g_text_queue;
TaskHandle_t g_sensor_task, g_fusion_task, g_telemetry_task, g_logger_task;

static nav_state_t s_nav;
static app_timing_t s_timing = {
    .sensor_latency = { UINT32_MAX, 0, 0, 0 },
    .sensor_period  = { UINT32_MAX, 0, 0, 0 },
    .fusion_period  = { UINT32_MAX, 0, 0, 0 },
};

uint32_t app_runtime_counter(void)
{
    return timebase_us();
}

/* ---- Nav state: written by fusion, read by telemetry ------------------ */

void nav_state_publish(const nav_state_t *s)
{
    /* A critical section stops task switches and the interrupts that may
     * call FreeRTOS (priority 5..15) for the few cycles the copy takes, so
     * the reader can never see half old, half new values. Keep critical
     * sections this short: they delay the IMU interrupts. */
    taskENTER_CRITICAL();
    s_nav = *s;
    taskEXIT_CRITICAL();
}

void nav_state_get(nav_state_t *s)
{
    taskENTER_CRITICAL();
    *s = s_nav;
    taskEXIT_CRITICAL();
}

/* ---- Timing windows ---------------------------------------------------- */

void app_timing_add_sensor(uint32_t latency_us, uint32_t period_us)
{
    taskENTER_CRITICAL();
    period_stats_add(&s_timing.sensor_latency, latency_us);
    if (period_us != 0u) {
        period_stats_add(&s_timing.sensor_period, period_us);
    }
    taskEXIT_CRITICAL();
}

void app_timing_add_fusion(uint32_t period_us)
{
    taskENTER_CRITICAL();
    period_stats_add(&s_timing.fusion_period, period_us);
    taskEXIT_CRITICAL();
}

void app_take_timing(app_timing_t *out)
{
    taskENTER_CRITICAL();
    *out = s_timing;
    period_stats_reset(&s_timing.sensor_latency);
    period_stats_reset(&s_timing.sensor_period);
    period_stats_reset(&s_timing.fusion_period);
    taskEXIT_CRITICAL();
}

/* ---- Text messages ----------------------------------------------------- */

static SemaphoreHandle_t s_text_mutex;

bool app_init(void)
{
    /* Queues copy items in and out, so each needs to know the item size.
     * 16 samples = 16 ms of slack if fusion falls behind; 8 text messages. */
    g_sample_queue = xQueueCreate(16, sizeof(imu_sample_t));
    g_text_queue = xQueueCreate(8, APP_TEXT_MAX);
    /* vsnprintf (from newlib, the C library) is not designed to be called
     * by two tasks at the same time. A mutex ("mutual exclusion") makes the
     * second caller wait until the first is done: the "resource management"
     * chapter of the FreeRTOS book. */
    s_text_mutex = xSemaphoreCreateMutex();
    return g_sample_queue != NULL && g_text_queue != NULL && s_text_mutex != NULL
           && logger_init();
}

void app_log(const char *fmt, ...)
{
    char msg[APP_TEXT_MAX];
    va_list args;
    va_start(args, fmt);
    xSemaphoreTake(s_text_mutex, portMAX_DELAY);
    vsnprintf(msg, sizeof msg, fmt, args);
    xSemaphoreGive(s_text_mutex);
    va_end(args);

    /* Copy into the queue; if it is full, drop the message rather than
     * block the calling task. */
    (void)xQueueSend(g_text_queue, msg, 0);
}
