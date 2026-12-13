/*
 * stm32_flash.h - Internal flash erase/program for the STM32F4 (RM0090 3.6).
 *
 * Important on real hardware: the F407 has a single flash bank, so while a
 * sector is being erased or programmed, any instruction fetch from flash
 * stalls the CPU (a 128 KB sector erase takes 1-2 s). Interrupts that run from
 * flash are delayed too. That is acceptable here because flash writes happen
 * only in the bootloader's updater and, rarely, when the app records a
 * boot-control change. The watchdog timeout (2 s) is chosen with that in mind.
 */
#ifndef STM32_FLASH_H
#define STM32_FLASH_H

#include <stdint.h>

typedef enum {
    FLASH_OK = 0,
    FLASH_ERR_TIMEOUT,
    FLASH_ERR_HW,          /* an error flag in FLASH_SR was set   */
    FLASH_ERR_ALIGN,       /* address or length not word-aligned  */
    FLASH_ERR_VERIFY,      /* read-back differs from what we wrote */
} flash_status_t;

flash_status_t flash_erase_sector(uint32_t sector);

/* Program len bytes (multiple of 4) from src to dst (word-aligned). Each
 * word is read back and compared. */
flash_status_t flash_program(uint32_t dst, const void *src, uint32_t len);

#endif /* STM32_FLASH_H */
