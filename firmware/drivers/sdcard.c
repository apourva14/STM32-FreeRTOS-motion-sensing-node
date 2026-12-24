/*
 * sdcard.c - See sdcard.h.
 */
#include "sdcard.h"

#include "gpio.h"
#include "spi.h"
#include "timebase.h"

#define SD_SPI   SPI2
#define CS_PORT  GPIOB
#define CS_PIN   12u

/* Command numbers. "ACMD" commands are "application" commands: they must
 * be preceded by CMD55, which says "the next command is an ACMD". */
#define CMD0    0u    /* GO_IDLE_STATE: reset, enter SPI mode           */
#define CMD8    8u    /* SEND_IF_COND: which voltage / card version     */
#define CMD16   16u   /* SET_BLOCKLEN: block size for old cards         */
#define CMD17   17u   /* READ_SINGLE_BLOCK                              */
#define CMD24   24u   /* WRITE_BLOCK                                    */
#define CMD55   55u   /* APP_CMD: next command is an ACMD               */
#define CMD58   58u   /* READ_OCR: tells high or standard capacity      */
#define ACMD41  (0x80u | 41u)   /* SD_SEND_OP_COND: start initialising  */

#define R1_IDLE          0x01u
#define TOKEN_DATA       0xFEu   /* "512 data bytes follow"              */
#define DATA_ACCEPTED    0x05u   /* low 5 bits of the write response     */

static bool s_ready;
/* High-capacity cards (SDHC/SDXC, 4 GB and up) are addressed by block
 * number; old standard-capacity cards by byte offset. */
static bool s_block_addressing;

/* Called while waiting for a busy card. This default does nothing (the
 * wait just spins). "weak" means another file may define a function with
 * the same name and the linker takes that one instead: app/logger_task.c
 * does, and sleeps for one RTOS tick so lower-priority tasks can run. */
__attribute__((weak)) void sd_busy_hook(void)
{
}

static uint8_t xfer(uint8_t out)
{
    return spi_xfer_byte(SD_SPI, out);
}

/* The card holds MISO busy (low) while it is working, and releases it to
 * 0xFF when ready. */
static bool wait_ready(uint32_t timeout_ms)
{
    const uint32_t start = timebase_us();
    do {
        if (xfer(0xFF) == 0xFF) {
            return true;
        }
        sd_busy_hook();   /* let other code run while the card works */
    } while ((uint32_t)(timebase_us() - start) < timeout_ms * 1000u);
    return false;
}

static void sd_deselect(void)
{
    gpio_write(CS_PORT, CS_PIN, true);
    /* One more byte of clock after CS goes high: the card only lets go of
     * MISO on a clock edge, and it finishes the last transfer with it. */
    (void)xfer(0xFF);
}

static bool sd_select(void)
{
    gpio_write(CS_PORT, CS_PIN, false);
    (void)xfer(0xFF);
    if (wait_ready(500)) {
        return true;
    }
    sd_deselect();
    return false;
}

/* Send a command and return its R1 response (0xFF = no response).
 * Leaves the card selected: the caller reads any further response bytes
 * and calls sd_deselect(). */
static uint8_t send_cmd(uint8_t cmd, uint32_t arg)
{
    if (cmd & 0x80u) {                  /* ACMD: send CMD55 first */
        cmd &= 0x7Fu;
        const uint8_t r1 = send_cmd(CMD55, 0);
        if (r1 > R1_IDLE) {
            return r1;
        }
    }

    sd_deselect();
    if (!sd_select()) {
        return 0xFF;
    }

    const uint8_t frame[6] = {
        (uint8_t)(0x40u | cmd),
        (uint8_t)(arg >> 24), (uint8_t)(arg >> 16), (uint8_t)(arg >> 8), (uint8_t)arg,
        /* In SPI mode the CRC is only checked for CMD0 and CMD8, whose
         * arguments are fixed, so their CRCs can be written down here.
         * For everything else any value with the end bit (1) will do. */
        (cmd == CMD0) ? 0x95u : (cmd == CMD8) ? 0x87u : 0x01u,
    };
    (void)spi_transfer(SD_SPI, frame, NULL, sizeof frame);

    /* The answer comes within 8 bytes; R1 always has bit 7 clear. */
    uint8_t r1 = 0xFF;
    for (int i = 0; i < 10; i++) {
        r1 = xfer(0xFF);
        if ((r1 & 0x80u) == 0u) {
            break;
        }
    }
    return r1;
}

sd_status_t sd_init(void)
{
    s_ready = false;
    gpio_clock_enable(CS_PORT);
    gpio_init_output(CS_PORT, CS_PIN, true);
    spi2_init();   /* slow: 328 kHz */

    /* At least 74 clock pulses with CS high, so the card can power up and
     * notice the SPI clock. 10 bytes = 80 clocks. */
    timebase_delay_ms(2);
    for (int i = 0; i < 10; i++) {
        (void)xfer(0xFF);
    }

    /* CMD0 with CS low: reset, and switch to SPI mode. Expect "idle". */
    uint8_t r1 = 0xFF;
    for (int tries = 0; tries < 10 && r1 != R1_IDLE; tries++) {
        r1 = send_cmd(CMD0, 0);
    }
    if (r1 != R1_IDLE) {
        sd_deselect();
        return SD_ERR_NO_CARD;
    }

    /* CMD8 exists only on version 2+ cards (every card made since ~2006).
     * Argument 0x1AA: "2.7-3.6 V, please echo 0xAA back". */
    bool v2 = false;
    if (send_cmd(CMD8, 0x1AAu) == R1_IDLE) {
        uint8_t r7[4];
        (void)spi_transfer(SD_SPI, NULL, r7, 4);
        if (r7[2] != 0x01u || r7[3] != 0xAAu) {
            sd_deselect();
            return SD_ERR_INIT;   /* wrong voltage range: unusable */
        }
        v2 = true;
    }

    /* ACMD41 until the card leaves the idle state (can take up to ~1 s).
     * Bit 30 (HCS) says "I can handle high-capacity cards". */
    const uint32_t start = timebase_us();
    do {
        r1 = send_cmd(ACMD41, v2 ? (1u << 30) : 0u);
    } while (r1 == R1_IDLE && (uint32_t)(timebase_us() - start) < 1000000u);
    if (r1 != 0x00u) {
        sd_deselect();
        return SD_ERR_INIT;
    }

    s_block_addressing = false;
    if (v2) {
        /* CMD58 reads the OCR register; bit 30 (CCS) = high capacity. */
        if (send_cmd(CMD58, 0) == 0x00u) {
            uint8_t ocr[4];
            (void)spi_transfer(SD_SPI, NULL, ocr, 4);
            s_block_addressing = (ocr[0] & 0x40u) != 0u;
        }
    }
    if (!s_block_addressing) {
        /* Standard capacity: make sure the block size is 512. */
        if (send_cmd(CMD16, 512) != 0x00u) {
            sd_deselect();
            return SD_ERR_INIT;
        }
    }
    sd_deselect();

    /* Initialisation done: full speed (42 MHz / 8 = 5.25 MHz). Cards allow
     * 25 MHz, but jumper wires on a breadboard often do not. */
    spi_set_divider(SD_SPI, SPI_DIV_8);
    s_ready = true;
    return SD_OK;
}

bool sd_is_ready(void)
{
    return s_ready;
}

static uint32_t card_address(uint32_t lba)
{
    return s_block_addressing ? lba : lba * 512u;
}

sd_status_t sd_read_block(uint32_t lba, uint8_t *buf)
{
    if (send_cmd(CMD17, card_address(lba)) != 0x00u) {
        sd_deselect();
        return SD_ERR_IO;
    }

    /* Wait for the "data follows" token (the card may need a while). */
    const uint32_t start = timebase_us();
    uint8_t token;
    do {
        token = xfer(0xFF);
    } while (token == 0xFF && (uint32_t)(timebase_us() - start) < 200000u);
    if (token != TOKEN_DATA) {
        sd_deselect();
        return (token == 0xFF) ? SD_ERR_TIMEOUT : SD_ERR_IO;
    }

    (void)spi_transfer(SD_SPI, NULL, buf, 512);
    uint8_t crc[2];
    (void)spi_transfer(SD_SPI, NULL, crc, 2);   /* CRC16: not checked */
    sd_deselect();
    return SD_OK;
}

sd_status_t sd_write_block(uint32_t lba, const uint8_t *buf)
{
    if (send_cmd(CMD24, card_address(lba)) != 0x00u) {
        sd_deselect();
        return SD_ERR_IO;
    }

    (void)xfer(0xFF);                 /* one byte gap before the data */
    (void)xfer(TOKEN_DATA);
    (void)spi_transfer(SD_SPI, buf, NULL, 512);
    const uint8_t crc[2] = { 0xFF, 0xFF };   /* not checked in SPI mode */
    (void)spi_transfer(SD_SPI, crc, NULL, 2);

    /* Data response: xxx0 0101 = accepted. */
    const uint8_t resp = xfer(0xFF);
    if ((resp & 0x1Fu) != DATA_ACCEPTED) {
        sd_deselect();
        return SD_ERR_IO;
    }

    /* The card now writes the block to its flash and holds MISO low
     * ("busy") until done: typically < 1 ms, sometimes 100+ ms. */
    const bool done = wait_ready(500);
    sd_deselect();
    return done ? SD_OK : SD_ERR_TIMEOUT;
}

sd_status_t sd_sync(void)
{
    if (!sd_select()) {
        return SD_ERR_TIMEOUT;
    }
    sd_deselect();
    return SD_OK;
}
