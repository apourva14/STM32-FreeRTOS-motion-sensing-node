/*
 * sd_diskio.c - The "disk I/O layer" FatFS needs: five functions that
 * connect FatFS to our SD card driver.
 *
 * FatFS (third_party/fatfs) knows everything about the FAT file system:
 * directories, file names, which blocks belong to which file. It knows
 * nothing about hardware. Whenever it needs a block it calls disk_read(),
 * and whenever it wants to save one it calls disk_write(). We write those
 * functions; FatFS's documentation calls this "the diskio layer"
 * (elm-chan.org/fsw/ff/doc/appnote.html).
 *
 * "pdrv" (physical drive) is always 0: we have one card.
 */
#include "ff.h"
#include "diskio.h"
#include "sdcard.h"

DSTATUS disk_status(BYTE pdrv)
{
    if (pdrv != 0u) {
        return STA_NOINIT;
    }
    return sd_is_ready() ? 0 : STA_NOINIT;
}

DSTATUS disk_initialize(BYTE pdrv)
{
    if (pdrv != 0u) {
        return STA_NOINIT;
    }
    if (!sd_is_ready() && sd_init() != SD_OK) {
        return STA_NOINIT;
    }
    return 0;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count)
{
    if (pdrv != 0u || !sd_is_ready()) {
        return RES_NOTRDY;
    }
    for (UINT i = 0; i < count; i++) {
        if (sd_read_block((uint32_t)sector + i, buff + 512u * i) != SD_OK) {
            return RES_ERROR;
        }
    }
    return RES_OK;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count)
{
    if (pdrv != 0u || !sd_is_ready()) {
        return RES_NOTRDY;
    }
    for (UINT i = 0; i < count; i++) {
        if (sd_write_block((uint32_t)sector + i, buff + 512u * i) != SD_OK) {
            return RES_ERROR;
        }
    }
    return RES_OK;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff)
{
    (void)buff;
    if (pdrv != 0u || !sd_is_ready()) {
        return RES_NOTRDY;
    }
    switch (cmd) {
    case CTRL_SYNC:
        /* f_sync() ends here: make sure the card finished writing. */
        return (sd_sync() == SD_OK) ? RES_OK : RES_ERROR;
    default:
        /* The other requests (card size, erase block size) are only needed
         * to format a card (f_mkfs), which this project does not do:
         * format the card on your computer as FAT32 instead. */
        return RES_PARERR;
    }
}
