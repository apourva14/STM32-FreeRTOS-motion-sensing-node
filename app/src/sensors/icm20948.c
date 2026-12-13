/*
 * icm20948.c - See icm20948.h. Portable C, unit-tested on the host against a
 * fake register file; runs unchanged against Renode's ICM20948 model and the
 * real chip.
 */
#include "icm20948.h"

/* ---- Register map (DS-000189 section 7) --------------------------------- */
#define REG_BANK_SEL            0x7Fu   /* in every bank; bank in bits [5:4] */

/* Bank 0 */
#define B0_WHO_AM_I             0x00u
#define B0_USER_CTRL            0x03u
#define B0_PWR_MGMT_1           0x06u
#define B0_PWR_MGMT_2           0x07u
#define B0_ACCEL_XOUT_H         0x2Du   /* ACCEL(6) GYRO(6) TEMP(2): 0x2D-0x3A */

#define PWR1_DEVICE_RESET       0x80u
#define PWR1_CLKSEL_AUTO        0x01u   /* best available clock (PLL) */

/* Bank 2 */
#define B2_GYRO_SMPLRT_DIV      0x00u
#define B2_GYRO_CONFIG_1        0x01u
#define B2_ACCEL_SMPLRT_DIV_1   0x10u
#define B2_ACCEL_SMPLRT_DIV_2   0x11u
#define B2_ACCEL_CONFIG         0x14u

#define CFG_FCHOICE             0x01u   /* enable the digital low-pass filter */
#define CFG_DLPF(n)             ((uint8_t)((n) << 3))
#define CFG_FS(n)               ((uint8_t)((n) << 1))

static const float k_accel_lsb[] = { 16384.0f, 8192.0f, 4096.0f, 2048.0f };
static const float k_gyro_lsb[] = { 131.0f, 65.5f, 32.8f, 16.4f };

static int select_bank(icm20948_t *dev, uint8_t bank)
{
    if (dev->bank == bank) {
        return 0;
    }
    int rc = dev->write(dev->bus, dev->addr, REG_BANK_SEL, (uint8_t)(bank << 4));
    if (rc == 0) {
        dev->bank = bank;
    }
    return rc;
}

static int write_reg(icm20948_t *dev, uint8_t bank, uint8_t reg, uint8_t value)
{
    if (select_bank(dev, bank) != 0) {
        return -1;
    }
    return dev->write(dev->bus, dev->addr, reg, value);
}

static int read_reg(icm20948_t *dev, uint8_t bank, uint8_t reg, uint8_t *buf, uint32_t len)
{
    if (select_bank(dev, bank) != 0) {
        return -1;
    }
    return dev->read(dev->bus, dev->addr, reg, buf, len);
}

static icm_status_t probe(icm20948_t *dev)
{
    static const uint8_t candidates[] = { ICM20948_ADDR_AD0_HIGH, ICM20948_ADDR_AD0_LOW };
    bool answered = false;

    for (unsigned i = 0; i < sizeof candidates; i++) {
        dev->addr = candidates[i];
        dev->bank = 0xFFu;   /* unknown: force a bank write */
        uint8_t who = 0;
        if (read_reg(dev, 0, B0_WHO_AM_I, &who, 1) != 0) {
            continue;
        }
        answered = true;
        if (who == ICM20948_WHO_AM_I_VALUE) {
            return ICM_OK;
        }
    }
    return answered ? ICM_ERR_WHO_AM_I : ICM_ERR_NOT_FOUND;
}

icm_status_t icm20948_init(icm20948_t *dev)
{
    icm_status_t st = probe(dev);
    if (st != ICM_OK) {
        return st;
    }

    /* Reset everything to defaults; the chip needs ~10 ms to come back. */
    if (write_reg(dev, 0, B0_PWR_MGMT_1, PWR1_DEVICE_RESET) != 0) {
        return ICM_ERR_BUS;
    }
    dev->delay_ms(20);
    dev->bank = 0xFFu;   /* reset returned the chip to bank 0; resync */

    const uint8_t gyro_cfg = (uint8_t)(CFG_FS(dev->gyro_fs) | CFG_DLPF(3) | CFG_FCHOICE);
    const uint8_t accel_cfg = (uint8_t)(CFG_FS(dev->accel_fs) | CFG_DLPF(3) | CFG_FCHOICE);

    const struct { uint8_t bank, reg, value; } seq[] = {
        { 0, B0_PWR_MGMT_1, PWR1_CLKSEL_AUTO },   /* wake up (clears SLEEP) */
        { 0, B0_PWR_MGMT_2, 0x00 },               /* all accel+gyro axes on */
        { 0, B0_USER_CTRL, 0x00 },                /* no FIFO / DMP / I2C master */
        { 2, B2_GYRO_SMPLRT_DIV, dev->sample_rate_div },
        { 2, B2_GYRO_CONFIG_1, gyro_cfg },        /* ~51 Hz DLPF, full-scale */
        { 2, B2_ACCEL_SMPLRT_DIV_1, 0x00 },
        { 2, B2_ACCEL_SMPLRT_DIV_2, dev->sample_rate_div },
        { 2, B2_ACCEL_CONFIG, accel_cfg },        /* ~50 Hz DLPF, full-scale */
    };
    for (unsigned i = 0; i < sizeof seq / sizeof seq[0]; i++) {
        if (write_reg(dev, seq[i].bank, seq[i].reg, seq[i].value) != 0) {
            return ICM_ERR_BUS;
        }
    }
    if (select_bank(dev, 0) != 0) {   /* data registers live in bank 0 */
        return ICM_ERR_BUS;
    }
    dev->delay_ms(10);

    dev->accel_lsb_per_g = k_accel_lsb[dev->accel_fs & 3u];
    dev->gyro_lsb_per_dps = k_gyro_lsb[dev->gyro_fs & 3u];
    return ICM_OK;
}

static int16_t be16(const uint8_t *p)
{
    return (int16_t)(((uint16_t)p[0] << 8) | p[1]);
}

void icm20948_convert(const icm20948_t *dev, const uint8_t raw[14], icm_sample_t *out)
{
    out->ax = (float)be16(&raw[0]) / dev->accel_lsb_per_g;
    out->ay = (float)be16(&raw[2]) / dev->accel_lsb_per_g;
    out->az = (float)be16(&raw[4]) / dev->accel_lsb_per_g;
    out->gx = (float)be16(&raw[6]) / dev->gyro_lsb_per_dps;
    out->gy = (float)be16(&raw[8]) / dev->gyro_lsb_per_dps;
    out->gz = (float)be16(&raw[10]) / dev->gyro_lsb_per_dps;
    /* DS-000189 table 15: TEMP_degC = (TEMP_OUT - RoomTemp_Offset)/333.87 + 21 */
    out->temp_c = (float)be16(&raw[12]) / 333.87f + 21.0f;
}

icm_status_t icm20948_read(icm20948_t *dev, icm_sample_t *out)
{
    uint8_t raw[14];
    if (read_reg(dev, 0, B0_ACCEL_XOUT_H, raw, sizeof raw) != 0) {
        return ICM_ERR_BUS;
    }
    icm20948_convert(dev, raw, out);
    return ICM_OK;
}
