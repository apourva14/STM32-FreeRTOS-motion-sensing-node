/*
 * main.c - Motion-node bootloader.
 *
 * On every reset:
 *   1. Bring up the UART (HSI clock, no PLL) and report why we reset.
 *   2. Load the boot-control record and validate both slots.
 *   3. Decide: boot the known-good slot, try a newly installed slot, roll
 *      back a failed trial, or stay in the updater (bootctl_decide()).
 *   4. Start the independent watchdog and jump to the chosen image.
 *
 * The watchdog is what makes rollback work for images that hang rather than
 * crash: the new image must keep feeding it, and must confirm itself, or the
 * next reset counts against its trial budget.
 */
#include <stdbool.h>
#include <stdint.h>

#include "board_boot.h"
#include "boot_uart.h"
#include "bootctl.h"
#include "flash_layout.h"
#include "image.h"
#include "stm32f4_regs.h"
#include "updater.h"

#define BOOTLOADER_VERSION "1.0.0"

/* IWDG: LSI (~32 kHz) / 64 = 500 Hz; reload 1000 -> ~2 s timeout. */
#define IWDG_PRESCALER_DIV64  4u
#define IWDG_RELOAD           1000u

static const char *reset_cause(uint32_t csr)
{
    if (csr & RCC_CSR_IWDGRSTF) return "watchdog";
    if (csr & RCC_CSR_WWDGRSTF) return "window watchdog";
    if (csr & RCC_CSR_SFTRSTF)  return "software";
    if (csr & RCC_CSR_BORRSTF)  return "power-on/brown-out";
    if (csr & RCC_CSR_PINRSTF)  return "reset pin";
    return "unknown";
}

static bool user_button_held(void)
{
    /* Discovery user button: PA0, active high, external pull-down. */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    (void)RCC->AHB1ENR;
    GPIOA->MODER &= ~(3u << 0);   /* input */
    uint32_t high = 0;
    for (uint32_t i = 0; i < 1000u; i++) {
        high += (GPIOA->IDR & 1u);
    }
    return high > 900u;
}

static void iwdg_start(void)
{
    IWDG->KR = IWDG_KEY_START;      /* also switches the LSI oscillator on */
    IWDG->KR = IWDG_KEY_UNLOCK;
    IWDG->PR = IWDG_PRESCALER_DIV64;
    IWDG->RLR = IWDG_RELOAD;
    for (uint32_t i = 0; i < 1000000u && IWDG->SR != 0u; i++) {
        /* wait for PR/RLR to reach the LSI clock domain */
    }
    IWDG->KR = IWDG_KEY_RELOAD;
}

/* Set the main stack pointer and branch. Must be naked: once MSP changes, the
 * compiler-managed stack frame of the caller is gone. */
__attribute__((naked, noreturn)) static void start_image(uint32_t sp, uint32_t pc)
{
    (void)sp;
    (void)pc;
    __asm volatile(
        "msr msp, r0  \n"
        "bx  r1       \n");
}

static void __attribute__((noreturn)) jump_to_image(uint32_t vector_addr)
{
    const uint32_t *vectors = (const uint32_t *)vector_addr;

    boot_uart_deinit();
    cpu_irq_disable();

    /* Leave the core as close to its reset state as possible. */
    SYSTICK->CTRL = 0;
    for (uint32_t i = 0; i < 8u; i++) {
        NVIC->ICER[i] = 0xFFFFFFFFu;
        NVIC->ICPR[i] = 0xFFFFFFFFu;
    }

    /* Relocate the vector table to the image (it sets VTOR again itself). */
    SCB->VTOR = vector_addr;
    cpu_dsb();
    cpu_isb();
    cpu_irq_enable();   /* PRIMASK = 0, as after a real reset */

    start_image(vectors[0], vectors[1]);
}

static void print_slot(uint32_t slot, image_status_t st)
{
    const image_header_t *h = (const image_header_t *)slot_base(slot);
    if (st == IMAGE_OK) {
        boot_uart_printf("[boot] slot %c: valid v%u.%u.%u (%s)\r\n", slot_name(slot),
                         (unsigned)FW_VERSION_MAJOR_OF(h->fw_version),
                         (unsigned)FW_VERSION_MINOR_OF(h->fw_version),
                         (unsigned)FW_VERSION_PATCH_OF(h->fw_version), h->git_rev);
    } else {
        boot_uart_printf("[boot] slot %c: %s\r\n", slot_name(slot), image_status_str(st));
    }
}

int main(void)
{
    const uint32_t csr = RCC->CSR;
    RCC->CSR |= RCC_CSR_RMVF;   /* clear reset flags for next time */

    boot_uart_init();
    boot_uart_printf("\r\n[boot] motion-node bootloader v%s (reset: %s)\r\n",
                     BOOTLOADER_VERSION, reset_cause(csr));

    if (!hw_crc_init()) {
        boot_uart_printf("[boot] warning: CRC unit self-test failed, using software CRC\r\n");
    }

    bootctl_record_t rec;
    bootctl_load(&g_bootctl_store, &rec);

    bool valid[SLOT_COUNT];
    for (uint32_t s = 0; s < SLOT_COUNT; s++) {
        const image_status_t st = image_validate((const void *)slot_base(s), slot_base(s), SLOT_SIZE,
                                                 SRAM_BASE_ADDR, SRAM_SIZE, hw_crc_words);
        valid[s] = (st == IMAGE_OK);
        print_slot(s, st);
    }
    boot_uart_printf("[boot] state: active=%c pending=%c trials=%u\r\n", slot_name(rec.active_slot),
                     slot_name(rec.pending_slot), (unsigned)rec.trials_left);

    if (user_button_held()) {
        boot_uart_printf("[boot] user button held: entering updater\r\n");
        updater_run(&rec, valid);
    }

    const boot_decision_t d = bootctl_decide(&rec, valid);
    if (d.record_changed) {
        boot_uart_printf("[boot] event: %s\r\n", bootctl_event_str(rec.last_event));
        if (bootctl_save(&g_bootctl_store, &rec) != 0) {
            boot_uart_printf("[boot] warning: could not save boot state\r\n");
        }
    }

    if (d.action == BOOT_ACTION_JUMP) {
        if (bootctl_is_trial(&rec, d.slot)) {
            boot_uart_printf("[boot] trial boot slot %c (%u tries left)\r\n", slot_name(d.slot),
                             (unsigned)rec.trials_left);
        }
        boot_uart_printf("[boot] booting slot %c\r\n", slot_name(d.slot));
        iwdg_start();
        jump_to_image(slot_base(d.slot) + IMAGE_HEADER_SIZE);
    }

    if (!valid[0] && !valid[1]) {
        boot_uart_printf("[boot] no valid image\r\n");
    }
    updater_run(&rec, valid);
}
