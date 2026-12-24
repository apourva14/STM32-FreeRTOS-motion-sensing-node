/*
 * sdcard.h - microSD card in SPI mode, on SPI2 (CS = PB12).
 *
 * An SD card is a small computer of its own. It starts in "SD bus" mode;
 * the sequence in sd_init() talks it into the simpler SPI mode and checks
 * it is ready. After that, data is read and written in blocks of 512 bytes
 * ("sectors"), each addressed by its number (LBA = logical block address).
 *
 * Reference: "SD Specifications Part 1: Physical Layer Simplified
 * Specification" (free from sdcard.org), chapter 7 "SPI Mode". ChaN's
 * application note "How to Use MMC/SDC" (elm-chan.org) explains the same
 * thing in a few pages and is the best place to start.
 *
 * Every command is 6 bytes:
 *   [0x40 | command number][argument: 4 bytes, MSB first][CRC7 << 1 | 1]
 * The card answers within 8 bytes with "R1", one status byte; 0x00 means
 * OK, 0x01 means "OK, but still in idle state (starting up)". Bit 7 of R1
 * is always 0, which is how you spot it among the 0xFF filler bytes.
 */
#ifndef SDCARD_H
#define SDCARD_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    SD_OK = 0,
    SD_ERR_NO_CARD,     /* no answer to CMD0: nothing there, or wiring    */
    SD_ERR_INIT,        /* answered but never finished starting up        */
    SD_ERR_TIMEOUT,     /* a read or write took too long                  */
    SD_ERR_IO,          /* the card rejected a command or the data        */
} sd_status_t;

/* Start the card. Call once; returns SD_OK when it is ready. */
sd_status_t sd_init(void);

bool sd_is_ready(void);

/* Read / write one 512-byte block. */
sd_status_t sd_read_block(uint32_t lba, uint8_t *buf);
sd_status_t sd_write_block(uint32_t lba, const uint8_t *buf);

/* Wait until the card has finished any internal write (FatFS "sync"). */
sd_status_t sd_sync(void);

/* Called over and over while the card is busy (after a write, it can take
 * 100+ ms). Empty by default; override it to sleep instead of spinning. */
void sd_busy_hook(void);

#endif /* SDCARD_H */
