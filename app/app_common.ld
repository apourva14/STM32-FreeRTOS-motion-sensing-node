/*
 * app_common.ld - Application layout inside a slot. Included by
 * app_slot_a.ld / app_slot_b.ld, which only differ in where FLASH starts.
 *
 *   ORIGIN(FLASH) + 0x000  .image_header  512 bytes, filled in by sign_image.py
 *   ORIGIN(FLASH) + 0x200  .isr_vector    VTOR points here
 *   ...                    .text, .rodata, .data load image
 */
ENTRY(Reset_Handler)

_estack = ORIGIN(RAM) + LENGTH(RAM);
_min_stack_size = 0x800;   /* main stack: startup code + interrupt handlers */

SECTIONS
{
    .image_header :
    {
        KEEP(*(.image_header))
    } > FLASH

    .isr_vector :
    {
        KEEP(*(.isr_vector))
    } > FLASH

    .text :
    {
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    .ARM.exidx :
    {
        *(.ARM.exidx*)
    } > FLASH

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

    ASSERT(SIZEOF(.image_header) == 0x200, "image header must be exactly 512 bytes")
    ASSERT(ADDR(.isr_vector) == ORIGIN(FLASH) + 0x200, "vector table must follow the header")
    ASSERT(_ebss + _min_stack_size <= _estack, "app: not enough RAM for the main stack")
}
