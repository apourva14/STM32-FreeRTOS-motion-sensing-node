/*
 * main.c - Phase 1, step 5: IMU samples arrive by interrupt + DMA.
 *
 * Step 4 asked the IMU for data in a loop ("polling") and waited for every
 * SPI byte. Now the IMU's data-ready pin starts each transfer and the DMA
 * moves the bytes (drivers/imu_stream.c). All 1000 samples per second are
 * read; the main loop only looks at the newest one when it wants to.
 *
 * Once per second it prints how many samples arrived in that second
 * (should be 1000) and the newest sample.
 *
 * LD2 keeps blinking at 1 Hz and the UART still echoes what you type.
 *
 * On the Mac:  screen /dev/tty.usbmodem* 115200
 * Tilt the board: the accel values follow gravity (about 1 g on the axis
 * that points up).
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "clock.h"
#include "gpio.h"
#include "icm42688.h"
#include "imu_stream.h"
#include "stm32f4xx.h"
#include "systick.h"
#include "uart.h"

#define LED_PORT GPIOA
#define LED_PIN  5u

#define REPORT_PERIOD_MS 1000u

static void print_sample(const icm42688_sample_t *s)
{
    /* printf with %f needs the "-u _printf_float" link option (see
     * CMakeLists.txt): newlib-nano leaves float printing out by default
     * to save flash. */
    printf("imu: acc[g] %+.3f %+.3f %+.3f | gyr[dps] %+.1f %+.1f %+.1f | T %.1f C\n",
           (double)s->accel_g[0], (double)s->accel_g[1], (double)s->accel_g[2],
           (double)s->gyro_dps[0], (double)s->gyro_dps[1], (double)s->gyro_dps[2],
           (double)s->temp_c);
}

int main(void)
{
    const bool pll_ok = clock_init();
    systick_init(SystemCoreClock);

    gpio_clock_enable(LED_PORT);
    gpio_init_output(LED_PORT, LED_PIN, false);

    uart2_init(clock_pclk1_hz(), 115200u);

    printf("\n\nmotion-node: Phase 1 bring-up\n");
    printf("clock: %s, SYSCLK %lu Hz, PCLK1 %lu Hz, PCLK2 %lu Hz\n",
           pll_ok ? "PLL" : "HSI (PLL failed!)", (unsigned long)SystemCoreClock,
           (unsigned long)clock_pclk1_hz(), (unsigned long)clock_pclk2_hz());

    uint8_t who = 0;
    const icm42688_status_t imu_status = icm42688_init(&who);
    const bool imu_ok = (imu_status == ICM_OK);
    if (imu_ok) {
        printf("imu: ICM-42688-P found (WHO_AM_I = 0x%02X)\n", who);
        imu_stream_start();
        printf("imu: streaming with EXTI (PC7) + DMA2\n");
    } else {
        /* Typical causes on real hardware: MISO/MOSI swapped, CS not wired,
         * breakout not powered, or SPI mode wrong. 0x00 or 0xFF usually
         * means nothing is driving MISO at all. */
        printf("imu: NOT found (WHO_AM_I = 0x%02X, expected 0x%02X)\n",
               who, ICM_WHO_AM_I_VALUE);
    }
    printf("Type something: every character is echoed back.\n");

    uint32_t last_blink_ms = millis();
    uint32_t last_report_ms = millis();
    uint32_t last_samples = imu_stream_samples();

    for (;;) {
        /* Blink: "has 500 ms passed since the last toggle?" Never blocks. */
        if (millis() - last_blink_ms >= 500u) {
            last_blink_ms += 500u;
            gpio_toggle(LED_PORT, LED_PIN);
        }

        /* Once per second: sample rate, health counters, newest sample. */
        if (imu_ok && millis() - last_report_ms >= REPORT_PERIOD_MS) {
            last_report_ms += REPORT_PERIOD_MS;

            const uint32_t samples = imu_stream_samples();
            printf("stream: %lu samples/s, %lu missed, %lu errors\n",
                   (unsigned long)(samples - last_samples),
                   (unsigned long)imu_stream_missed(),
                   (unsigned long)imu_stream_errors());
            last_samples = samples;

            uint8_t raw[ICM_DATA_LEN];
            if (imu_stream_latest(raw)) {
                icm42688_sample_t sample;
                icm42688_convert(raw, &sample);
                print_sample(&sample);
            }
        }

        /* Echo: send back whatever arrives. Enter (CR) becomes a new line. */
        uint8_t c;
        while (uart2_read_byte(&c)) {
            if (c == '\r') {
                uart2_write("\r\n", 2);
            } else {
                uart2_write(&c, 1);
            }
        }
    }
}
