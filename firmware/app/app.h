/*
 * app.h - What the tasks share with each other.
 *
 * Phase 2 splits the firmware into tasks: small programs that FreeRTOS runs
 * "at the same time" by switching between them. Each task is an endless
 * loop that waits for something (a notification, a queue item, a point in
 * time), does its job, and waits again. While a task waits, it uses no CPU.
 *
 *   ICM-42688-P --DMA--> sensor_task --g_sample_queue--> fusion_task
 *    (1000/s)          (1000/s, prio 5)                 (400/s, prio 4)
 *                           |                                |
 *                           v log blocks                     v nav state
 *                      logger_task  (prio 2)          telemetry_task (prio 3)
 *                       -> SD card                     -> USART2 -> your Mac
 *
 * Rules for sharing data between tasks (and interrupts), used below:
 *   1. Queues: copy data from one task to another. Safe by design.
 *   2. Counters: each counter is written by ONE task only; others only read
 *      it. A 32-bit read or write is a single instruction on the Cortex-M,
 *      so a reader never sees half an update.
 *   3. Anything bigger that two tasks touch is copied inside a short
 *      critical section (taskENTER_CRITICAL), see nav_state_publish().
 */
#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include <stdint.h>

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#include "period_stats.h"

/* ---- Task priorities: higher number = more important ------------------ */
#define PRIO_SENSOR     5   /* must keep up with 1000 samples/s           */
#define PRIO_FUSION     4   /* 400 Hz, a fixed amount of maths per run    */
#define PRIO_TELEMETRY  3   /* 100 Hz; the UART is slow but interrupt-driven */
#define PRIO_LOGGER     2   /* SD card writes can block for 100+ ms       */
#define PRIO_BLINK      1   /* the LED: least important                   */
/* priority 0 is FreeRTOS's idle task: it runs when nothing else can.     */

#define FUSION_HZ       400u
#define TELEMETRY_HZ    100u

/* One IMU sample in physical units (from sensor_task to fusion_task). */
typedef struct {
    uint32_t t_us;          /* when the IMU signalled "data ready" */
    float accel_g[3];
    float gyro_dps[3];
} imu_sample_t;

/* The newest result of the fusion (read by telemetry_task). */
typedef struct {
    uint32_t t_us;          /* time stamp of the newest sample used */
    float q[4];             /* orientation quaternion (lib/madgwick.h) */
    float accel_g[3];       /* the averaged sample that went in */
    float gyro_dps[3];
    bool valid;             /* false until the first fusion run */
} nav_state_t;

/* Health counters. Each one has exactly one writer (named in the comment). */
typedef struct {
    volatile uint32_t samples;          /* sensor: samples processed           */
    volatile uint32_t sensor_overruns;  /* sensor: woke up late, a sample lost */
    volatile uint32_t sensor_timeouts;  /* sensor: no sample for 20 ms         */
    volatile uint32_t queue_drops;      /* sensor: fusion queue was full       */
    volatile uint32_t log_drops;        /* sensor: no free log block           */
    volatile uint32_t fusion_runs;      /* fusion: filter steps                */
    volatile uint32_t fusion_empty;     /* fusion: woke up, no new samples     */
    volatile uint32_t sd_blocks;        /* logger: 512-byte blocks written     */
    volatile uint32_t sd_errors;        /* logger: failed writes or syncs      */
    volatile bool imu_ok;               /* sensor: IMU found and streaming     */
    volatile bool sd_ok;                /* logger: card mounted, file open     */
} app_counters_t;

extern app_counters_t g_cnt;

/* Timing windows, reset once per second by the telemetry task. Written by
 * the named task, swapped by app_take_timing() inside a critical section. */
typedef struct {
    period_stats_t sensor_latency;  /* data-ready edge -> sensor task running */
    period_stats_t sensor_period;   /* between sensor task wake-ups (1000 us)  */
    period_stats_t fusion_period;   /* between fusion task wake-ups (2500 us)  */
} app_timing_t;

void app_timing_add_sensor(uint32_t latency_us, uint32_t period_us);
void app_timing_add_fusion(uint32_t period_us);
void app_take_timing(app_timing_t *out);   /* copy and start a new window */

/* Queues (created by app_init) and task handles (set in main.c). */
extern QueueHandle_t g_sample_queue;   /* imu_sample_t, sensor -> fusion   */
extern QueueHandle_t g_text_queue;     /* text messages, any task -> telemetry */
extern TaskHandle_t g_sensor_task, g_fusion_task, g_telemetry_task, g_logger_task;

void nav_state_publish(const nav_state_t *s);
void nav_state_get(nav_state_t *s);

/* Create the queues, the mutex and the logger's block pool. Call once in
 * main, before the scheduler starts. */
bool app_init(void);

/* Send a short text message to your Mac (as a telemetry TEXT frame), like
 * printf. For use in tasks only, not in interrupts. Messages longer than
 * APP_TEXT_MAX - 1 characters are cut off. */
#define APP_TEXT_MAX 64u
void app_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* Task bodies (one file each). */
void sensor_task(void *arg);
void fusion_task(void *arg);
void telemetry_task(void *arg);
void logger_task(void *arg);

/* Logger interface (app/logger_task.c). logger_init() is called by
 * app_init(); logger_put_sample() by the sensor task. */
bool logger_init(void);
void logger_put_sample(uint32_t t_us, const int16_t raw[6]);

/* Run-time counter for FreeRTOS CPU statistics (FreeRTOSConfig.h). */
uint32_t app_runtime_counter(void);

#endif /* APP_H */
