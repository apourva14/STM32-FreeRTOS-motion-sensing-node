/*
 * icm42688.c - See icm42688.h.
 */
#include "icm42688.h"

#include "gpio.h"
#include "spi.h"
#include "timebase.h"

#define CS_PORT GPIOB
#define CS_PIN  6u

/* Register values (DS-000347 register descriptions) */
#define DEVICE_CONFIG_SOFT_RESET  0x01u
#define INT_CONFIG_INT1_PULSED_PUSHPULL_ACTIVE_HIGH 0x03u  /* bit1 push-pull, bit0 active high, bit2=0 pulsed */
#define INT_CONFIG0_DRDY_CLEAR_ON_DATA_READ 0x20u          /* [5:4] = 10b */
#define INT_CONFIG1_ASYNC_RESET   0x10u
#define INT_SOURCE0_UI_DRDY_INT1_EN 0x08u   /* bit 3 */
#define PWR_MGMT0_ACCEL_GYRO_LN   0x0Fu   /* [3:2] gyro = 11 low noise, [1:0] accel = 11 low noise */
#define ODR_1KHZ                  0x06u
#define GYRO_FS_1000DPS           (1u << 5)
#define ACCEL_FS_8G               (1u << 5)

/* Sensitivity for the full-scale ranges chosen above (datasheet tables
 * "Gyroscope specifications" / "Accelerometer specifications"). */
#define ACCEL_LSB_PER_G     4096.0f   /* +-8 g     */
#define GYRO_LSB_PER_DPS    32.8f     /* +-1000 dps */
#define TEMP_LSB_PER_C      132.48f   /* TEMP_degC = TEMP_DATA / 132.48 + 25 */

void icm42688_cs_low(void)
{
    gpio_write(CS_PORT, CS_PIN, false);
}

void icm42688_cs_high(void)
{
    gpio_write(CS_PORT, CS_PIN, true);
}

uint8_t icm42688_read_reg(uint8_t reg)
{
    const uint8_t tx[2] = { (uint8_t)(reg | ICM_SPI_READ), 0x00 };
    uint8_t rx[2] = { 0, 0 };
    icm42688_cs_low();
    spi1_transfer(tx, rx, 2);
    icm42688_cs_high();
    return rx[1];   /* rx[0] arrived while we were still sending the address */
}

void icm42688_write_reg(uint8_t reg, uint8_t value)
{
    const uint8_t tx[2] = { (uint8_t)(reg & ~ICM_SPI_READ), value };
    icm42688_cs_low();
    spi1_transfer(tx, NULL, 2);
    icm42688_cs_high();
}

icm42688_status_t icm42688_init(uint8_t *who_am_i)
{
    /* CS idles high (not selected). Set the level before making it an output. */
    gpio_clock_enable(CS_PORT);
    gpio_init_output(CS_PORT, CS_PIN, true);
    spi1_init();

    timebase_delay_ms(10);   /* the chip needs a moment after power-up */

    /* The chip can talk I2C or SPI; it switches to SPI on the first SPI
     * transaction. So the very first read may be garbage: read twice. */
    (void)icm42688_read_reg(ICM_REG_WHO_AM_I);
    uint8_t id = icm42688_read_reg(ICM_REG_WHO_AM_I);
    if (who_am_i != NULL) {
        *who_am_i = id;
    }
    if (id != ICM_WHO_AM_I_VALUE) {
        return ICM_ERR_WHO_AM_I;
    }

    /* Start from a known state: soft reset, then wait at least 1 ms. Reading
     * INT_STATUS afterwards clears its RESET_DONE flag. */
    icm42688_write_reg(ICM_REG_BANK_SEL, 0);
    icm42688_write_reg(ICM_REG_DEVICE_CONFIG, DEVICE_CONFIG_SOFT_RESET);
    timebase_delay_ms(2);
    (void)icm42688_read_reg(ICM_REG_INT_STATUS);

    /* INT1 pin: push-pull, active high, a short pulse per event. */
    icm42688_write_reg(ICM_REG_INT_CONFIG, INT_CONFIG_INT1_PULSED_PUSHPULL_ACTIVE_HIGH);

    /* The datasheet says to clear INT_ASYNC_RESET (default 1) for the INT
     * pins to work properly. Read-modify-write to keep the other bits. */
    const uint8_t cfg1 = icm42688_read_reg(ICM_REG_INT_CONFIG1);
    icm42688_write_reg(ICM_REG_INT_CONFIG1, (uint8_t)(cfg1 & ~INT_CONFIG1_ASYNC_RESET));

    /* Clear the data-ready status when the data registers are read. Our
     * burst read touches them on every sample, so the interrupt re-arms
     * without an extra read of INT_STATUS. */
    icm42688_write_reg(ICM_REG_INT_CONFIG0, INT_CONFIG0_DRDY_CLEAR_ON_DATA_READ);

    /* Route "data ready" to the INT1 pin, and nothing else. (After reset
     * this register routes "reset done" to INT1; we replace that.) */
    icm42688_write_reg(ICM_REG_INT_SOURCE0, INT_SOURCE0_UI_DRDY_INT1_EN);

    /* Full-scale range and output data rate. */
    icm42688_write_reg(ICM_REG_GYRO_CONFIG0, GYRO_FS_1000DPS | ODR_1KHZ);
    icm42688_write_reg(ICM_REG_ACCEL_CONFIG0, ACCEL_FS_8G | ODR_1KHZ);

    /* Switch both sensors on (low-noise mode). The gyro takes about 30 ms to
     * start, and the datasheet asks for no register writes for 200 us after
     * changing PWR_MGMT0. */
    icm42688_write_reg(ICM_REG_PWR_MGMT0, PWR_MGMT0_ACCEL_GYRO_LN);
    timebase_delay_ms(50);

    /* Check the chip is still answering after all that. */
    id = icm42688_read_reg(ICM_REG_WHO_AM_I);
    if (who_am_i != NULL) {
        *who_am_i = id;
    }
    return (id == ICM_WHO_AM_I_VALUE) ? ICM_OK : ICM_ERR_WHO_AM_I;
}

/* The chip sends each 16-bit value high byte first ("big-endian"). The
 * Cortex-M is little-endian, so assemble it by hand. The cast to int16_t
 * makes values above 0x7FFF negative (two's complement). */
static int16_t be16(const uint8_t *p)
{
    return (int16_t)(((uint16_t)p[0] << 8) | p[1]);
}

void icm42688_convert(const uint8_t raw[ICM_DATA_LEN], icm42688_sample_t *out)
{
    out->temp_c = (float)be16(&raw[0]) / TEMP_LSB_PER_C + 25.0f;
    for (int axis = 0; axis < 3; axis++) {
        out->accel_g[axis] = (float)be16(&raw[2 + 2 * axis]) / ACCEL_LSB_PER_G;
        out->gyro_dps[axis] = (float)be16(&raw[8 + 2 * axis]) / GYRO_LSB_PER_DPS;
    }
}

bool icm42688_read_sample(icm42688_sample_t *out)
{
    /* One transaction: address byte, then 14 dummy bytes to clock the data
     * out. tx is all zeros except the first byte. */
    uint8_t tx[1 + ICM_DATA_LEN] = { ICM_REG_TEMP_DATA1 | ICM_SPI_READ };
    uint8_t rx[1 + ICM_DATA_LEN];

    icm42688_cs_low();
    const bool ok = spi1_transfer(tx, rx, sizeof tx);
    icm42688_cs_high();

    if (ok) {
        icm42688_convert(&rx[1], out);
    }
    return ok;
}
