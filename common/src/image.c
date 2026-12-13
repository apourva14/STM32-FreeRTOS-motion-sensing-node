/*
 * image.c - Firmware image validation. Portable C, unit-tested on the host.
 *
 * The bootloader must never jump into garbage, so the checks go from cheap to
 * expensive and each one catches a different failure:
 *   erased slot -> wrong magic -> corrupt header -> image linked for the other
 *   slot -> impossible size -> implausible vector table -> corrupt payload.
 */
#include "image.h"


#define HEADER_CRC_WORDS (offsetof(image_header_t, header_crc) / 4u)

image_status_t image_check_header(const image_header_t *hdr, uint32_t slot_addr,
                                  uint32_t slot_size, image_crc_fn crc)
{
    if (hdr->magic == 0xFFFFFFFFu) {
        return IMAGE_ERR_EMPTY;
    }
    if (hdr->magic != IMAGE_MAGIC) {
        return IMAGE_ERR_MAGIC;
    }
    if (hdr->header_version != IMAGE_HEADER_VERSION || hdr->header_size != sizeof(image_header_t)) {
        return IMAGE_ERR_HEADER_FORMAT;
    }
    if (crc((const uint32_t *)hdr, HEADER_CRC_WORDS) != hdr->header_crc) {
        return IMAGE_ERR_HEADER_CRC;
    }
    if (hdr->vector_addr != slot_addr + sizeof(image_header_t)) {
        return IMAGE_ERR_WRONG_SLOT;
    }
    if (hdr->image_size < 8u || (hdr->image_size & 3u) != 0u ||
        hdr->image_size > slot_size - sizeof(image_header_t)) {
        return IMAGE_ERR_SIZE;
    }
    return IMAGE_OK;
}

image_status_t image_validate(const void *mem, uint32_t slot_addr, uint32_t slot_size,
                              uint32_t ram_base, uint32_t ram_size, image_crc_fn crc)
{
    const image_header_t *hdr = (const image_header_t *)mem;
    image_status_t st = image_check_header(hdr, slot_addr, slot_size, crc);
    if (st != IMAGE_OK) {
        return st;
    }

    /* Vector table: word 0 is the initial stack pointer, word 1 the reset
     * handler. The SP must point into RAM (it may equal the top of RAM because
     * the stack is full-descending) and be 8-byte aligned (AAPCS). The reset
     * handler must be a Thumb address (bit 0 set) inside this image. */
    const uint32_t *vectors = (const uint32_t *)((const uint8_t *)mem + sizeof(image_header_t));
    const uint32_t sp = vectors[0];
    const uint32_t pc = vectors[1];
    const uint32_t img_start = hdr->vector_addr;
    const uint32_t img_end = img_start + hdr->image_size;

    if (sp <= ram_base || sp > ram_base + ram_size || (sp & 7u) != 0u) {
        return IMAGE_ERR_VECTORS;
    }
    if ((pc & 1u) == 0u || (pc & ~1u) < img_start || (pc & ~1u) >= img_end) {
        return IMAGE_ERR_VECTORS;
    }

    if (crc(vectors, hdr->image_size / 4u) != hdr->image_crc) {
        return IMAGE_ERR_IMAGE_CRC;
    }
    return IMAGE_OK;
}

const char *image_status_str(image_status_t status)
{
    switch (status) {
    case IMAGE_OK:                return "valid";
    case IMAGE_ERR_EMPTY:         return "empty";
    case IMAGE_ERR_MAGIC:         return "bad magic";
    case IMAGE_ERR_HEADER_FORMAT: return "unknown header format";
    case IMAGE_ERR_HEADER_CRC:    return "header CRC mismatch";
    case IMAGE_ERR_WRONG_SLOT:    return "linked for the other slot";
    case IMAGE_ERR_SIZE:          return "bad size";
    case IMAGE_ERR_VECTORS:       return "bad vector table";
    case IMAGE_ERR_IMAGE_CRC:     return "image CRC mismatch";
    }
    return "?";
}
