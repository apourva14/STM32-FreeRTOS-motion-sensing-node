/*
 * logger_task.c - Writes every IMU sample to a file on the microSD card.
 *
 * The problem: an SD card is fast on average but sometimes stops for
 * 100+ ms while it erases flash internally. The IMU does not wait, so the
 * samples must be parked somewhere meanwhile.
 *
 * The answer is a pool of 512-byte blocks (one SD sector each) and two
 * queues of block numbers:
 *
 *   free queue --> sensor_task fills a block with 32 records --> full queue
 *        ^                                                          |
 *        +------------- logger_task writes it to the file <---------+
 *
 * This is the guide's "double buffer" with more than two buffers: 16 blocks
 * = 512 samples = half a second of slack for a slow card. If the pool ever
 * runs out, samples are dropped and counted (g_cnt.log_drops) instead of
 * stopping the sensor task.
 *
 * File format (all little-endian), read by host/log2csv.py:
 *   block 0:   header: "MNLG", version, record size, scale factors, rate
 *   block 1..: 32 records of 16 bytes:
 *              [t_us: u32][ax ay az: i16][gx gy gz: i16]  (raw IMU counts)
 *
 * f_sync() once per second writes FatFS's bookkeeping (file size, FAT) to
 * the card, so if the power goes, at most the last second is lost.
 */
#include <string.h>

#include "app.h"
#include "ff.h"
#include "sdcard.h"
#include "telemetry.h"   /* tlm_put_* helpers, handy for the header too */

#define LOG_BLOCK_SIZE     512u
#define LOG_RECORD_SIZE    16u
#define LOG_RECORDS_PER_BLOCK (LOG_BLOCK_SIZE / LOG_RECORD_SIZE)   /* 32 */
#define LOG_POOL_BLOCKS    16u
#define LOG_SYNC_MS        1000u
#define LOG_MAX_ERRORS     10u    /* in a row: give up (card removed?) */

static uint8_t s_pool[LOG_POOL_BLOCKS][LOG_BLOCK_SIZE];
static QueueHandle_t s_free;   /* uint8_t block numbers ready to fill   */
static QueueHandle_t s_full;   /* uint8_t block numbers ready to write  */
static volatile bool s_running;   /* logger_task sets it once the file is open */

/* Used only by the sensor task (logger_put_sample). */
static int s_cur = -1;          /* block being filled, -1 = none */
static uint32_t s_cur_records;

static FATFS s_fs;
static FIL s_file;

bool logger_init(void)
{
    s_free = xQueueCreate(LOG_POOL_BLOCKS, sizeof(uint8_t));
    s_full = xQueueCreate(LOG_POOL_BLOCKS, sizeof(uint8_t));
    if (s_free == NULL || s_full == NULL) {
        return false;
    }
    for (uint8_t i = 0; i < LOG_POOL_BLOCKS; i++) {
        (void)xQueueSend(s_free, &i, 0);
    }
    return true;
}

/* Called by sensor_task for every sample. Never waits. */
void logger_put_sample(uint32_t t_us, const int16_t raw[6])
{
    if (!s_running) {
        return;   /* no card, or not ready yet */
    }
    if (s_cur < 0) {
        uint8_t idx;
        if (xQueueReceive(s_free, &idx, 0) != pdTRUE) {
            g_cnt.log_drops++;   /* every block is waiting to be written */
            return;
        }
        s_cur = idx;
        s_cur_records = 0;
    }

    uint8_t *p = &s_pool[s_cur][s_cur_records * LOG_RECORD_SIZE];
    p = tlm_put_u32(p, t_us);
    for (int i = 0; i < 6; i++) {
        p = tlm_put_u16(p, (uint16_t)raw[i]);
    }

    if (++s_cur_records == LOG_RECORDS_PER_BLOCK) {
        const uint8_t idx = (uint8_t)s_cur;
        /* Cannot fail: the full queue has room for every block. */
        (void)xQueueSend(s_full, &idx, 0);
        s_cur = -1;
    }
}

/* While the card is busy, sleep one tick instead of spinning, so that the
 * blink task and the idle task still get to run (drivers/sdcard.c). */
void sd_busy_hook(void)
{
    if (xTaskGetSchedulerState() == taskSCHEDULER_RUNNING) {
        vTaskDelay(1);
    }
}

/* Find the first unused name LOG00000.BIN, LOG00001.BIN, ... and create it.
 * FA_CREATE_NEW fails with FR_EXIST if the name is taken. */
static FRESULT open_new_file(char name[13])
{
    for (uint32_t n = 0; n < 100000u; n++) {
        name[0] = 'L'; name[1] = 'O'; name[2] = 'G';
        uint32_t v = n;
        for (int i = 7; i >= 3; i--) {
            name[i] = (char)('0' + v % 10u);
            v /= 10u;
        }
        memcpy(&name[8], ".BIN", 5);
        const FRESULT fr = f_open(&s_file, name, FA_WRITE | FA_CREATE_NEW);
        if (fr != FR_EXIST) {
            return fr;
        }
    }
    return FR_DENIED;
}

static FRESULT write_header(void)
{
    uint8_t *h = s_pool[0];   /* the pool is not in use yet */
    memset(h, 0, LOG_BLOCK_SIZE);
    memcpy(h, "MNLG", 4);                  /* "motion-node log" */
    uint8_t *p = h + 4;
    p = tlm_put_u16(p, 1u);                /* format version */
    p = tlm_put_u16(p, LOG_RECORD_SIZE);
    p = tlm_put_u16(p, 4096u);             /* accel counts per g   (+-8 g)      */
    p = tlm_put_u16(p, 328u);              /* gyro counts per 10 dps (+-1000 dps: 32.8/dps) */
    p = tlm_put_u16(p, 1000u);             /* samples per second */
    (void)p;
    UINT written = 0;
    const FRESULT fr = f_write(&s_file, h, LOG_BLOCK_SIZE, &written);
    return (fr == FR_OK && written != LOG_BLOCK_SIZE) ? FR_DISK_ERR : fr;
}

void logger_task(void *arg)
{
    (void)arg;

    /* f_mount with option 1 mounts now: starts the card (sd_init via
     * drivers/sd_diskio.c) and reads the FAT file system on it. */
    FRESULT fr = f_mount(&s_fs, "", 1);
    if (fr != FR_OK) {
        app_log("sd: no card or no FAT file system (error %d)", (int)fr);
        vTaskSuspend(NULL);
    }
    char name[13];
    fr = open_new_file(name);
    if (fr == FR_OK) {
        fr = write_header();
    }
    if (fr == FR_OK) {
        fr = f_sync(&s_file);
    }
    if (fr != FR_OK) {
        app_log("sd: cannot create a log file (error %d)", (int)fr);
        vTaskSuspend(NULL);
    }
    app_log("sd: logging to %s", name);
    g_cnt.sd_ok = true;
    s_running = true;

    uint32_t errors_in_a_row = 0;
    TickType_t last_sync = xTaskGetTickCount();
    for (;;) {
        /* Wait (at most 100 ms, so the sync below still happens) for a
         * full block. */
        uint8_t idx;
        if (xQueueReceive(s_full, &idx, pdMS_TO_TICKS(100)) == pdTRUE) {
            UINT written = 0;
            fr = f_write(&s_file, s_pool[idx], LOG_BLOCK_SIZE, &written);
            (void)xQueueSend(s_free, &idx, 0);   /* the block can be reused */
            if (fr == FR_OK && written == LOG_BLOCK_SIZE) {
                g_cnt.sd_blocks++;
                errors_in_a_row = 0;
            } else {
                g_cnt.sd_errors++;   /* e.g. the card is full */
                errors_in_a_row++;
            }
        }

        if (xTaskGetTickCount() - last_sync >= pdMS_TO_TICKS(LOG_SYNC_MS)) {
            last_sync = xTaskGetTickCount();
            if (f_sync(&s_file) != FR_OK) {
                g_cnt.sd_errors++;
                errors_in_a_row++;
            }
        }

        if (errors_in_a_row >= LOG_MAX_ERRORS) {
            s_running = false;
            g_cnt.sd_ok = false;
            (void)f_close(&s_file);
            app_log("sd: too many errors, logging stopped");
            vTaskSuspend(NULL);
        }
    }
}
