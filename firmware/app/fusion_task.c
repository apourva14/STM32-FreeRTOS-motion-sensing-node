/*
 * fusion_task.c - Turns IMU samples into orientation, 400 times a second.
 *
 * Every 2.5 ms it takes all samples that arrived since last time (2 or 3,
 * because samples come at 1000/s), averages them (less noise), and runs one
 * step of the Madgwick filter (lib/madgwick.c). The result goes to
 * nav_state, where the telemetry task picks it up.
 *
 * xTaskDelayUntil() vs vTaskDelay(): vTaskDelay(5) means "sleep 5 ticks
 * from NOW", so the time this task spends working is added to every period
 * and the rate drifts. xTaskDelayUntil(&last, 5) means "wake 5 ticks after
 * the LAST wake-up": a fixed rate, whatever the work takes.
 */
#include <math.h>

#include "app.h"
#include "madgwick.h"
#include "timebase.h"

#define FUSION_PERIOD_TICKS  (configTICK_RATE_HZ / FUSION_HZ)   /* 2000 / 400 = 5 */
#define DEG_TO_RAD           (3.14159265f / 180.0f)

/* Filter gain (see madgwick.h). For the first 2 seconds a large gain lets
 * the orientation snap to gravity quickly, whatever position the board was
 * switched on in; after that, the normal small gain. */
#define BETA_START   1.0f
#define BETA_NORMAL  0.1f
#define START_RUNS   (2u * FUSION_HZ)

void fusion_task(void *arg)
{
    (void)arg;

    madgwick_t filter;
    madgwick_init(&filter, BETA_START);

    uint32_t prev_sample_t = 0;
    uint32_t last_wake_us = 0;
    TickType_t last_wake = xTaskGetTickCount();

    for (;;) {
        xTaskDelayUntil(&last_wake, FUSION_PERIOD_TICKS);

        const uint32_t now_us = timebase_us();
        if (last_wake_us != 0u) {
            app_timing_add_fusion(now_us - last_wake_us);
        }
        last_wake_us = now_us;

        /* Take everything that is waiting (timeout 0: do not wait). */
        imu_sample_t s;
        float acc[3] = { 0, 0, 0 };
        float gyr[3] = { 0, 0, 0 };
        uint32_t n = 0;
        uint32_t newest_t = 0;
        while (xQueueReceive(g_sample_queue, &s, 0) == pdTRUE) {
            for (int i = 0; i < 3; i++) {
                acc[i] += s.accel_g[i];
                gyr[i] += s.gyro_dps[i];
            }
            newest_t = s.t_us;
            n++;
        }
        if (n == 0u) {
            g_cnt.fusion_empty++;
            continue;
        }
        for (int i = 0; i < 3; i++) {
            acc[i] /= (float)n;
            gyr[i] /= (float)n;
        }

        /* dt from the sample time stamps (not from this task's wake-up
         * times, which jitter): the IMU's clock is what the gyro integrates
         * against. Limited to a sane range in case of a gap. */
        float dt = 1.0f / (float)FUSION_HZ;
        if (prev_sample_t != 0u) {
            dt = (float)(newest_t - prev_sample_t) * 1e-6f;
            if (dt <= 0.0f || dt > 0.05f) {
                dt = 1.0f / (float)FUSION_HZ;
            }
        }
        prev_sample_t = newest_t;

        if (g_cnt.fusion_runs == START_RUNS) {
            filter.beta = BETA_NORMAL;
        }
        /* The filter wants radians per second. */
        madgwick_update_imu(&filter,
                            gyr[0] * DEG_TO_RAD, gyr[1] * DEG_TO_RAD, gyr[2] * DEG_TO_RAD,
                            acc[0], acc[1], acc[2], dt);

        nav_state_t st = { .t_us = newest_t, .valid = true };
        for (int i = 0; i < 4; i++) {
            st.q[i] = filter.q[i];
        }
        for (int i = 0; i < 3; i++) {
            st.accel_g[i] = acc[i];
            st.gyro_dps[i] = gyr[i];
        }
        nav_state_publish(&st);
        g_cnt.fusion_runs++;
    }
}
