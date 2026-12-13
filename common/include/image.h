/*
 * image.h - The firmware image header and its validation.
 *
 * Every application image starts with a 512-byte header, followed directly by
 * the vector table and the rest of the program:
 *
 *   slot + 0x000  image_header_t   (512 bytes)
 *   slot + 0x200  vector table     (VTOR points here)
 *   slot + ...    .text, .rodata, .data initialisers
 *
 * The linker reserves the header and fills in the fields known at build time.
 * tools/sign_image.py fills in image_size, image_crc and header_crc after the
 * build. The byte offsets below are mirrored in that script; the
 * _Static_asserts keep the two in step.
 */
#ifndef IMAGE_H
#define IMAGE_H

#include <stddef.h>
#include <stdint.h>

#define IMAGE_MAGIC          0x474D4E4Du   /* "MNMG" in memory: Motion Node iMaGe */
#define IMAGE_HEADER_VERSION 1u

typedef struct {
    uint32_t magic;           /* 0x000 IMAGE_MAGIC                              */
    uint16_t header_version;  /* 0x004 IMAGE_HEADER_VERSION                     */
    uint16_t header_size;     /* 0x006 sizeof(image_header_t) = 0x200           */
    uint32_t image_size;      /* 0x008 bytes after the header (multiple of 4)   */
    uint32_t image_crc;       /* 0x00C CRC of those bytes (STM32 word CRC)      */
    uint32_t vector_addr;     /* 0x010 absolute address of the vector table     */
    uint32_t fw_version;      /* 0x014 (major << 16) | (minor << 8) | patch     */
    char     git_rev[16];     /* 0x018 NUL-terminated `git describe` output     */
    char     board[16];       /* 0x028 NUL-terminated board name                */
    uint8_t  reserved[452];   /* 0x038 zero                                     */
    uint32_t header_crc;      /* 0x1FC CRC of bytes 0x000-0x1FB (STM32 word CRC)*/
} image_header_t;

_Static_assert(sizeof(image_header_t) == 0x200, "header must be 512 bytes");
_Static_assert(offsetof(image_header_t, image_size) == 0x08, "sign_image.py offset");
_Static_assert(offsetof(image_header_t, image_crc) == 0x0C, "sign_image.py offset");
_Static_assert(offsetof(image_header_t, vector_addr) == 0x10, "sign_image.py offset");
_Static_assert(offsetof(image_header_t, header_crc) == 0x1FC, "sign_image.py offset");

#define FW_VERSION_PACK(maj, min, pat) (((uint32_t)(maj) << 16) | ((uint32_t)(min) << 8) | (uint32_t)(pat))
#define FW_VERSION_MAJOR_OF(v)         (((v) >> 16) & 0xFFu)
#define FW_VERSION_MINOR_OF(v)         (((v) >> 8) & 0xFFu)
#define FW_VERSION_PATCH_OF(v)         ((v) & 0xFFu)

typedef enum {
    IMAGE_OK = 0,
    IMAGE_ERR_EMPTY,          /* slot is erased (magic reads 0xFFFFFFFF)       */
    IMAGE_ERR_MAGIC,          /* something is there, but not one of our images */
    IMAGE_ERR_HEADER_FORMAT,  /* unknown header_version / header_size          */
    IMAGE_ERR_HEADER_CRC,     /* header bytes corrupted                        */
    IMAGE_ERR_WRONG_SLOT,     /* linked for the other slot                     */
    IMAGE_ERR_SIZE,           /* zero, too large for the slot, or unaligned    */
    IMAGE_ERR_VECTORS,        /* initial SP / reset vector are not plausible   */
    IMAGE_ERR_IMAGE_CRC,      /* payload corrupted or incompletely written     */
} image_status_t;

/* CRC over 32-bit words using STM32 hardware semantics (see crc32.h). The
 * bootloader passes the hardware CRC unit here; tests pass the software one. */
typedef uint32_t (*image_crc_fn)(const uint32_t *words, size_t nwords);

/*
 * Validate the image in a slot.
 *   mem       - where the slot's bytes can be read (on target: (void *)slot_addr)
 *   slot_addr - the address the slot is mapped at on the target
 *   slot_size - size of the slot in bytes
 *   ram_base / ram_size - valid range for the initial stack pointer
 * mem must be 4-byte aligned.
 */
image_status_t image_validate(const void *mem, uint32_t slot_addr, uint32_t slot_size,
                              uint32_t ram_base, uint32_t ram_size, image_crc_fn crc);

/* Check only the header (used by the updater before it erases anything). */
image_status_t image_check_header(const image_header_t *hdr, uint32_t slot_addr,
                                  uint32_t slot_size, image_crc_fn crc);

const char *image_status_str(image_status_t status);

#endif /* IMAGE_H */
