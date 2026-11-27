ENTRY(_start)
SECTIONS
{
    . = 0x8000;
    .text   : { *(.text.entry) *(.text*) }
    .rodata : { *(.rodata*) }
    .data   : { *(.data*) }
    .bss    : { __bss_start = .; *(.bss*) *(COMMON) __bss_end = .; }
    /DISCARD/ : { *(.note*) *(.comment) *(.eh_frame*) }
    ASSERT(__bss_end < 0x80000, "kernel too large for low memory")
}
