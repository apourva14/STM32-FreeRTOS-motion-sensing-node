/*
 * startup.c - Bootloader reset handler and (minimal) vector table.
 *
 * The bootloader runs with interrupts unused, so only the 16 Cortex-M system
 * exception entries are needed. Any fault prints a marker and resets: a
 * bootloader that hangs is worse than one that retries.
 */
#include <stdint.h>

#include "stm32f4_regs.h"

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
int main(void);
void boot_uart_panic(const char *msg);

void Reset_Handler(void);
void Fault_Handler(void);

void Reset_Handler(void)
{
    /* Copy initialised data from flash to RAM, then zero .bss. */
    uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata;) {
        *dst++ = *src++;
    }
    for (uint32_t *dst = &_sbss; dst < &_ebss;) {
        *dst++ = 0;
    }
    main();
    for (;;) {
    }
}

void Fault_Handler(void)
{
    boot_uart_panic("\r\n[boot] FAULT - resetting\r\n");
    system_reset();
}

__attribute__((section(".isr_vector"), used))
const void *const g_boot_vectors[16] = {
    &_estack,                 /* 0  initial stack pointer */
    (void *)Reset_Handler,    /* 1  reset                 */
    (void *)Fault_Handler,    /* 2  NMI                   */
    (void *)Fault_Handler,    /* 3  HardFault             */
    (void *)Fault_Handler,    /* 4  MemManage             */
    (void *)Fault_Handler,    /* 5  BusFault              */
    (void *)Fault_Handler,    /* 6  UsageFault            */
    0, 0, 0, 0,               /* 7-10 reserved            */
    (void *)Fault_Handler,    /* 11 SVCall                */
    (void *)Fault_Handler,    /* 12 DebugMonitor          */
    0,                        /* 13 reserved              */
    (void *)Fault_Handler,    /* 14 PendSV                */
    (void *)Fault_Handler,    /* 15 SysTick               */
};
