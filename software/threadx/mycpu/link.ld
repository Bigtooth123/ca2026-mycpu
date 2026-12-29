/* Link script for ThreadX on MyCPU: 4 MiB RAM, pools at 0x8010_0000. */
OUTPUT_ARCH(riscv)
ENTRY(_start)

MEMORY
{
    RAM (rwx) : ORIGIN = 0x80000000, LENGTH = 4M
}

SECTIONS
{
    .text : ALIGN(4) {
        KEEP(*(.text.start))
        *(.text .text.*)
    } > RAM

    .rodata : ALIGN(4) {
        *(.rodata .rodata.*)
        *(.srodata .srodata.*)
    } > RAM

    .data : ALIGN(4) {
        *(.data .data.*)
    } > RAM

    .sdata : ALIGN(4) {
        __global_pointer$ = . + 0x800;
        *(.sdata .sdata.*)
    } > RAM

    .bss (NOLOAD) : ALIGN(4) {
        __bss_start = .;
        *(.sbss .sbss.*)
        *(.scommon)
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > RAM

    /* The tagged range of the term project: 16 KiB at 0x8010_0000. */
    .pools 0x80100000 (NOLOAD) : ALIGN(16) {
        __pools_start = .;
        *(.pools .pools.*)
        . = ALIGN(16);
        __pools_end = .;
    } > RAM
    ASSERT(__bss_end <= 0x80100000, "the program overlaps the pools")
    ASSERT(__pools_end <= 0x80104000, "the pools exceed 16 KiB")

    /* ThreadX takes the memory from _end up to the stack as its first free memory. */
    . = 0x80104000;
    _end = .;

    __stack_top = ORIGIN(RAM) + LENGTH(RAM);
    ASSERT(__stack_top % 16 == 0, "the ABI needs a 16-byte aligned stack")
    ASSERT(__stack_top - 64K >= _end, "no room for the stack")

    /DISCARD/ : {
        *(.comment)
        *(.note .note.*)
        *(.eh_frame .eh_frame.*)
    }
}
