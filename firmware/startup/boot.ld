/*
 * boot.ld - Linker script, first version: the program uses the whole flash.
 * (Phase 3 splits flash into bootloader + slot A + slot B.)
 *
 * A linker script answers two questions:
 *   1. Where are flash and RAM?                       -> MEMORY
 *   2. Which piece of the program goes where?         -> SECTIONS
 *
 * Section names you will see in the .map file:
 *   .isr_vector  the vector table; must be first in flash
 *   .text        machine code
 *   .rodata      constants (const tables, string literals)
 *   .data        globals with an initial value: live in RAM, but their
 *                initial values are stored in flash and copied at reset
 *   .bss         globals without an initial value: live in RAM, zeroed at reset
 */
ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08000000, LENGTH = 512K
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 128K
}

/* The stack starts at the top of RAM and grows down. */
_estack = ORIGIN(RAM) + LENGTH(RAM);

/* Fail the build if RAM is so full that less than this is left for the
 * stack and the heap (printf needs a little heap). */
_min_stack_size = 0x1000;   /* 4 KB */
_min_heap_size  = 0x0800;   /* 2 KB */

SECTIONS
{
    .isr_vector :
    {
        . = ALIGN(4);
        KEEP(*(.isr_vector))     /* KEEP: never removed by --gc-sections */
        . = ALIGN(4);
    } > FLASH

    .text :
    {
        . = ALIGN(4);
        *(.text*)
        *(.rodata*)
        KEEP(*(.init))           /* used by the C library */
        KEEP(*(.fini))
        . = ALIGN(4);
    } > FLASH

    /* Stack-unwinding tables the C library may reference. */
    .ARM.exidx :
    {
        *(.ARM.exidx*)
    } > FLASH

    /* .data: runs from RAM ("> RAM"), stored in flash ("AT > FLASH"). */
    _sidata = LOADADDR(.data);
    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /* The heap starts after .bss. The C library's malloc (used once by
     * printf for its buffer) looks for the symbol "end". */
    PROVIDE(end = _ebss);

    ASSERT(_ebss + _min_heap_size + _min_stack_size <= _estack,
           "Not enough RAM left for the stack and heap")
}
