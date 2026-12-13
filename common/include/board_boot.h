/*
 * board_boot.h - Target-side glue shared by the bootloader and the app:
 * hardware CRC and the boot-control store on the real flash.
 */
#ifndef BOARD_BOOT_H
#define BOARD_BOOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "bootctl.h"

/* Enable the CRC unit and check it against the software CRC. Returns true if
 * the hardware unit is usable; otherwise hw_crc_words() falls back to the
 * software implementation. */
bool hw_crc_init(void);

/* STM32 word CRC (see crc32.h), using the hardware unit when available. */
uint32_t hw_crc_words(const uint32_t *words, size_t nwords);

/* The boot-control store backed by flash sectors 2 and 3. */
extern const bootctl_store_t g_bootctl_store;

#endif /* BOARD_BOOT_H */
