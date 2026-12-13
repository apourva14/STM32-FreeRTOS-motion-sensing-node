/*
 * icm20948.h - TDK InvenSense ICM-20948 9-axis IMU driver (accelerometer +
 * gyroscope + temperature; the AK09916 magnetometer is not used yet).
 *
 * The driver does not touch any hardware itself: it talks through two
 * function pointers (register read / register write). The application plugs
 * in the STM32 I2C driver; the host unit tests plug in a fake register file.
 * The same pattern makes it easy to switch the bus to SPI later.
 *
 * Datasheet: ICM-20948 DS-000189 rev 1.3, section 7 (register map). The
 * registers are split into four banks selected by REG_BANK_SEL (0x7F).
 */
#ifndef ICM20948_H
#define ICM20948_H

#include <stdbool.h>
#include <stdint.h>

#define ICM20948_ADDR_AD0_LOW   0x68u
#define ICM20948_ADDR_AD0_HIGH  0x69u   /* default on most breakout boards */
#define ICM20948_WHO_AM_I_VALUE 0xEAu

typedef enum {
    ICM_ACCEL_2G = 0, ICM_ACCEL_4G, ICM_ACCEL_8G, ICM_ACCEL_16G,
} icm_accel_fs_t;

typedef enum {
    ICM_GYRO_250DPS = 0, ICM_GYRO_500DPS, ICM_GYRO_1000DPS, ICM_GYRO_2000DPS,
} icm_gyro_fs_t;

/* Bus access: return 0 on success. */
typedef int (*icm_read_fn)(void *bus, uint8_t addr, uint8_t reg, uint8_t *buf, uint32_t len);
typedef int (*icm_write_fn)(void *bus, uint8_t addr, uint8_t reg, uint8_t value);
typedef void (*icm_delay_fn)(uint32_t ms);

typedef struct {
    /* set by the caller before icm20948_init() */
    void *bus;
    icm_read_fn read;
    icm_write_fn write;
    icm_delay_fn delay_ms;
    icm_accel_fs_t accel_fs;
    icm_gyro_fs_t gyro_fs;
    uint8_t sample_rate_div;       /* ODR = 1125 Hz / (1 + div) */
    /* filled in by the driver */
    uint8_t addr;
    uint8_t bank;
    float accel_lsb_per_g;
    float gyro_lsb_per_dps;
} icm20948_t;

typedef struct {
    float ax, ay, az;    /* g     */
    float gx, gy, gz;    /* deg/s */
    float temp_c;        /* deg C */
} icm_sample_t;

typedef enum {
    ICM_OK = 0,
    ICM_ERR_BUS,          /* I2C transfer failed                 */
    ICM_ERR_NOT_FOUND,    /* nothing answered at 0x68 or 0x69     */
    ICM_ERR_WHO_AM_I,     /* something answered, but not an ICM-20948 */
} icm_status_t;

/* Probe 0x69 then 0x68, check WHO_AM_I, reset, wake up and configure. */
icm_status_t icm20948_init(icm20948_t *dev);

/* Read accel, gyro and temperature in one 14-byte burst and scale them. */
icm_status_t icm20948_read(icm20948_t *dev, icm_sample_t *out);

/* Exposed for the unit tests. */
void icm20948_convert(const icm20948_t *dev, const uint8_t raw[14], icm_sample_t *out);

#endif /* ICM20948_H */
