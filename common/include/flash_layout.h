/*
 * flash_layout.h - Where everything lives in the STM32F407VG's 1 MB of flash.
 *
 * STM32F407 sectors (RM0090 table 5):
 *   0-3  : 4 x 16 KB   0x0800_0000 - 0x0800_FFFF
 *   4    : 1 x 64 KB   0x0801_0000 - 0x0801_FFFF
 *   5-11 : 7 x 128 KB  0x0802_0000 - 0x080F_FFFF
 *
 *   +-------------+------------+----------------------------------------+
 *   | Sectors     | Address    | Use                                    |
 *   +-------------+------------+----------------------------------------+
 *   | 0-1  (32K)  | 0x08000000 | Bootloader                             |
 *   | 2    (16K)  | 0x08008000 | Boot-control log, copy 0               |
 *   | 3    (16K)  | 0x0800C000 | Boot-control log, copy 1               |
 *   | 4-5  (192K) | 0x08010000 | Unused (see note)                      |
 *   | 6-7  (256K) | 0x08040000 | Slot A: image header + application     |
 *   | 8-9  (256K) | 0x08080000 | Slot B: image header + application     |
 *   | 10-11(256K) | 0x080C0000 | Free (future: data log)                |
 *   +-------------+------------+----------------------------------------+
 *
 * Note: sectors 4 and 5 are left unused on purpose. Their sizes differ from
 * the 128 KB slot size, and Renode's STM32F4 flash-controller model (as of
 * v1.16) declares them with sizes that differ from RM0090. Keeping the slots in
 * sectors 6-9 means an erase behaves identically in simulation and on silicon.
 *
 * Porting to the Nucleo-F446RE (512 KB, sectors 0-7): put slot A in sector 6
 * and slot B in sector 7 (128 KB each). See docs/HARDWARE.md.
 */
#ifndef FLASH_LAYOUT_H
#define FLASH_LAYOUT_H

#include <stdint.h>

#define FLASH_BASE_ADDR         0x08000000u

#define BOOTLOADER_ADDR         0x08000000u
#define BOOTLOADER_SIZE         0x00008000u   /* 32 KB, sectors 0-1 */

#define BOOTCTL_SECTOR0_ADDR    0x08008000u   /* sector 2 */
#define BOOTCTL_SECTOR1_ADDR    0x0800C000u   /* sector 3 */
#define BOOTCTL_SECTOR_SIZE     0x00004000u
#define BOOTCTL_SECTOR0_NUM     2u
#define BOOTCTL_SECTOR1_NUM     3u

#define SLOT_A_ADDR             0x08040000u   /* sectors 6-7 */
#define SLOT_B_ADDR             0x08080000u   /* sectors 8-9 */
#define SLOT_SIZE               0x00040000u   /* 256 KB */
#define SLOT_A_FIRST_SECTOR     6u
#define SLOT_B_FIRST_SECTOR     8u
#define SLOT_SECTOR_COUNT       2u
#define SLOT_SECTOR_SIZE        0x00020000u   /* 128 KB */

/* The image header occupies the first 512 bytes of a slot; the vector table
 * follows. 512-byte alignment satisfies VTOR's alignment rule for the F407's
 * 98-entry table (the table size rounded up to a power of two). */
#define IMAGE_HEADER_SIZE       0x200u

#define SRAM_BASE_ADDR          0x20000000u
#define SRAM_SIZE               0x00020000u   /* 128 KB main SRAM (SRAM1+SRAM2) */

#define SLOT_COUNT              2u
#define SLOT_NONE               0xFFu

static inline uint32_t slot_base(uint32_t slot)
{
    return (slot == 0u) ? SLOT_A_ADDR : SLOT_B_ADDR;
}

static inline uint32_t slot_first_sector(uint32_t slot)
{
    return (slot == 0u) ? SLOT_A_FIRST_SECTOR : SLOT_B_FIRST_SECTOR;
}

static inline char slot_name(uint32_t slot)
{
    return (slot == 0u) ? 'A' : (slot == 1u) ? 'B' : '-';
}

#endif /* FLASH_LAYOUT_H */
