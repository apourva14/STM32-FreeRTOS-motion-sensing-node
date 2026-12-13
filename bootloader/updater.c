/*
 * updater.c - UART firmware updater (runs inside the bootloader).
 *
 * Safety properties:
 *   - Only the slot that is NOT the known-good one is ever erased, so the
 *     running firmware can always be booted again.
 *   - The image header is written last. Until then the slot's first word is
 *     0xFFFFFFFF and the slot reads as "empty", so a power cut mid-update can
 *     never leave something that looks like a valid image.
 *   - After END the whole image is validated again (header + CRC + vectors)
 *     before the slot is marked for a trial boot. The application must then
 *     confirm itself, or the bootloader rolls back (see bootctl.c).
 */
#include "updater.h"

#include <string.h>

#include "board_boot.h"
#include "boot_uart.h"
#include "flash_layout.h"
#include "image.h"
#include "stm32_flash.h"
#include "stm32f4_regs.h"
#include "update_proto.h"

/* Poll budget for one received byte, and how many empty polls in a row count
 * as "the host went away". Loop-count timing is approximate (it depends on the
 * clock and, in Renode, on the emulator's speed), which is fine for an idle
 * timeout of roughly a minute. */
#define RX_POLL_LOOPS        20000u
#define IDLE_EXIT_POLLS      3000u

static upd_parser_t s_parser;
static image_header_t s_header;   /* header received with BEGIN */
static bool s_receiving;

static void respond(uint8_t cmd, uint8_t status, uint8_t info)
{
    const uint8_t r[4] = { UPD_SOF, (uint8_t)(cmd | 0x80u), status, info };
    boot_uart_write(r, sizeof r);
}

static uint32_t rd_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint8_t handle_begin(uint8_t target)
{
    if (s_parser.len != sizeof(image_header_t)) {
        return UPD_ERR_LENGTH;
    }
    memcpy(&s_header, s_parser.payload, sizeof s_header);
    const image_status_t st = image_check_header(&s_header, slot_base(target), SLOT_SIZE, hw_crc_words);
    if (st == IMAGE_ERR_WRONG_SLOT) {
        return UPD_ERR_WRONG_SLOT;
    }
    if (st != IMAGE_OK) {
        return UPD_ERR_HEADER;
    }
    for (uint32_t i = 0; i < SLOT_SECTOR_COUNT; i++) {
        if (flash_erase_sector(slot_first_sector(target) + i) != FLASH_OK) {
            return UPD_ERR_FLASH;
        }
    }
    s_receiving = true;
    return UPD_OK;
}

static uint8_t handle_data(uint8_t target)
{
    if (!s_receiving) {
        return UPD_ERR_STATE;
    }
    if (s_parser.len < 8u || ((s_parser.len - 4u) & 3u) != 0u) {
        return UPD_ERR_LENGTH;
    }
    const uint32_t offset = rd_le32(s_parser.payload);
    const uint32_t n = s_parser.len - 4u;
    const uint32_t end = IMAGE_HEADER_SIZE + s_header.image_size;
    if (offset < IMAGE_HEADER_SIZE || (offset & 3u) != 0u || offset + n > end) {
        return UPD_ERR_OFFSET;
    }
    if (flash_program(slot_base(target) + offset, s_parser.payload + 4, n) != FLASH_OK) {
        return UPD_ERR_FLASH;
    }
    return UPD_OK;
}

static uint8_t handle_end(uint8_t target, bootctl_record_t *rec)
{
    if (!s_receiving) {
        return UPD_ERR_STATE;
    }
    const uint32_t base = slot_base(target);
    const uint32_t *payload = (const uint32_t *)(base + IMAGE_HEADER_SIZE);
    if (hw_crc_words(payload, s_header.image_size / 4u) != s_header.image_crc) {
        return UPD_ERR_IMAGE_CRC;
    }
    if (flash_program(base, &s_header, sizeof s_header) != FLASH_OK) {
        return UPD_ERR_FLASH;
    }
    if (image_validate((const void *)base, base, SLOT_SIZE, SRAM_BASE_ADDR, SRAM_SIZE,
                       hw_crc_words) != IMAGE_OK) {
        return UPD_ERR_FLASH;
    }
    bootctl_mark_installed(rec, target);
    if (bootctl_save(&g_bootctl_store, rec) != 0) {
        return UPD_ERR_FLASH;
    }
    s_receiving = false;
    return UPD_OK;
}

void updater_run(bootctl_record_t *rec, const bool slot_valid[2])
{
    const uint8_t target = bootctl_update_target(rec);
    const bool can_exit = rec->active_slot < SLOT_COUNT && slot_valid[rec->active_slot];
    uint32_t idle_polls = 0;

    /* Blue LED (PD15) on while the updater is waiting. */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIODEN;
    (void)RCC->AHB1ENR;
    GPIOD->MODER = (GPIOD->MODER & ~(3u << 30)) | (1u << 30);
    GPIOD->BSRR = 1u << 15;

    boot_uart_printf("[boot] updater ready, target slot %c\r\n", slot_name(target));
    upd_parser_reset(&s_parser);
    s_receiving = false;

    for (;;) {
        uint8_t byte;
        if (!boot_uart_getc(&byte, RX_POLL_LOOPS)) {
            if (can_exit && ++idle_polls >= IDLE_EXIT_POLLS && !s_receiving) {
                boot_uart_printf("[boot] updater idle, rebooting\r\n");
                boot_uart_flush();
                system_reset();
            }
            continue;
        }
        idle_polls = 0;

        const upd_parse_result_t r = upd_parser_feed(&s_parser, byte);
        if (r == UPD_PARSE_IN_PROGRESS) {
            continue;
        }
        if (r == UPD_PARSE_FRAME_BAD) {
            respond(s_parser.cmd, UPD_ERR_FRAME_CRC, 0);
            continue;
        }

        uint8_t status;
        switch (s_parser.cmd) {
        case UPD_CMD_HELLO:
            respond(UPD_CMD_HELLO, UPD_OK, target);
            continue;
        case UPD_CMD_BEGIN:
            status = handle_begin(target);
            break;
        case UPD_CMD_DATA:
            status = handle_data(target);
            break;
        case UPD_CMD_END:
            status = handle_end(target, rec);
            respond(UPD_CMD_END, status, target);
            if (status == UPD_OK) {
                boot_uart_printf("\r\n[boot] update installed in slot %c, rebooting\r\n",
                                 slot_name(target));
                boot_uart_flush();
                system_reset();
            }
            continue;
        case UPD_CMD_REBOOT:
            respond(UPD_CMD_REBOOT, UPD_OK, 0);
            boot_uart_flush();
            system_reset();
        default:
            status = UPD_ERR_UNKNOWN_CMD;
            break;
        }
        respond(s_parser.cmd, status, 0);
    }
}
