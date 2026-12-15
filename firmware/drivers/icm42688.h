/*
 * icm42688.h - TDK InvenSense ICM-42688-P 6-axis IMU over SPI1.
 *
 * Datasheet: DS-000347 (ICM-42688-P), section "Register map" (user bank 0)
 * and the SPI interface description. Keep it open while reading the .c file.
 *
 * SPI protocol of this chip:
 *   - Every transaction starts with one byte: the register address, with
 *     bit 7 = 1 for a read and 0 for a write.
 *   - A write sends one more byte: the value.
 *   - A read clocks out one dummy byte per register; the chip answers with
 *     the register contents. Reading several bytes in one transaction
 *     ("burst") continues at the next address automatically.
 *   - CS (PB6) must be low for the whole transaction.
 *
 * Configuration used here:
 *   accelerometer +-8 g,  1 kHz output data rate (ODR), low-noise mode
 *   gyroscope  +-1000 dps, 1 kHz ODR, low-noise mode
 *   INT1: push-pull, active high, pulsed, one pulse per new sample
 */
#ifndef ICM42688_H
#define ICM42688_H

#include <stdbool.h>
#include <stdint.h>

/* ---- Register addresses (user bank 0) ------------------------------------ */
#define ICM_REG_DEVICE_CONFIG   0x11u   /* bit 0: soft reset                      */
#define ICM_REG_INT_CONFIG      0x14u   /* INT1 polarity, drive, pulse/latch      */
#define ICM_REG_TEMP_DATA1      0x1Du   /* first of 14 data bytes: TEMP, ACCEL, GYRO */
#define ICM_REG_ACCEL_DATA_X1   0x1Fu
#define ICM_REG_GYRO_DATA_X1    0x25u
#define ICM_REG_INT_STATUS      0x2Du   /* bit 3 DATA_RDY, bit 4 RESET_DONE       */
#define ICM_REG_PWR_MGMT0       0x4Eu   /* accel/gyro on/off and mode             */
#define ICM_REG_GYRO_CONFIG0    0x4Fu   /* [7:5] full scale, [3:0] ODR            */
#define ICM_REG_ACCEL_CONFIG0   0x50u   /* [7:5] full scale, [3:0] ODR            */
#define ICM_REG_INT_CONFIG0     0x63u   /* when interrupt status bits clear       */
#define ICM_REG_INT_CONFIG1     0x64u   /* bit 4 INT_ASYNC_RESET                  */
#define ICM_REG_INT_SOURCE0     0x65u   /* bit 3: data ready -> INT1              */
#define ICM_REG_WHO_AM_I        0x75u
#define ICM_REG_BANK_SEL        0x76u

#define ICM_WHO_AM_I_VALUE      0x47u
#define ICM_SPI_READ            0x80u   /* bit 7 of the address byte */
#define ICM_DATA_LEN            14u     /* TEMP(2) + ACCEL XYZ(6) + GYRO XYZ(6) */

/* One sample, converted to physical units. */
typedef struct {
    float temp_c;        /* degrees Celsius */
    float accel_g[3];    /* x, y, z in g (1 g = 9.81 m/s^2) */
    float gyro_dps[3];   /* x, y, z in degrees per second */
} icm42688_sample_t;

typedef enum {
    ICM_OK = 0,
    ICM_ERR_SPI,         /* the SPI peripheral timed out */
    ICM_ERR_WHO_AM_I,    /* wrong ID: wiring, power, or a different chip */
} icm42688_status_t;

/* Set up SPI1 and the CS pin, reset and configure the IMU.
 * who_am_i (may be NULL) receives the ID that was read, for error messages. */
icm42688_status_t icm42688_init(uint8_t *who_am_i);

/* Single-register access (each is one complete CS-low ... CS-high transaction). */
uint8_t icm42688_read_reg(uint8_t reg);
void icm42688_write_reg(uint8_t reg, uint8_t value);

/* Read the 14 data bytes in one burst and convert them (polling). */
bool icm42688_read_sample(icm42688_sample_t *out);

/* Convert the 14 raw data bytes (big-endian, starting at TEMP_DATA1). */
void icm42688_convert(const uint8_t raw[ICM_DATA_LEN], icm42688_sample_t *out);

/* Chip-select control, also used by the DMA streaming code in step 5. */
void icm42688_cs_low(void);
void icm42688_cs_high(void);

#endif /* ICM42688_H */
