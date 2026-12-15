/*
 * main.c - Phase 1, step 4: talk to the ICM-42688-P IMU over SPI, polling.
 *
 * At start-up the firmware reads the IMU's WHO_AM_I register (expects 0x47),
 * configures it, then prints one sample every 200 ms. "Polling" means the
 * CPU asks for data when it wants it and waits for each SPI byte; step 5
 * replaces this with an interrupt + DMA so the CPU does not wait.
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
#include "stm32f4xx.h"
#include "systick.h"
#include "uart.h"

#define LED_PORT GPIOA
#define LED_PIN  5u

#define PRINT_PERIOD_MS 200u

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
    } else {
        /* Typical causes on real hardware: MISO/MOSI swapped, CS not wired,
         * breakout not powered, or SPI mode wrong. 0x00 or 0xFF usually
         * means nothing is driving MISO at all. */
        printf("imu: NOT found (WHO_AM_I = 0x%02X, expected 0x%02X)\n",
               who, ICM_WHO_AM_I_VALUE);
    }
    printf("Type something: every character is echoed back.\n");

    uint32_t last_blink_ms = millis();
    uint32_t last_print_ms = millis();

    for (;;) {
        /* Blink: "has 500 ms passed since the last toggle?" Never blocks. */
        if (millis() - last_blink_ms >= 500u) {
            last_blink_ms += 500u;
            gpio_toggle(LED_PORT, LED_PIN);
        }

        /* Read and print one IMU sample every PRINT_PERIOD_MS. */
        if (imu_ok && millis() - last_print_ms >= PRINT_PERIOD_MS) {
            last_print_ms += PRINT_PERIOD_MS;
            icm42688_sample_t sample;
            if (icm42688_read_sample(&sample)) {
                print_sample(&sample);
            } else {
                printf("imu: SPI timeout\n");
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
