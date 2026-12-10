ENTRY(_start)
OUTPUT_FORMAT(elf64-x86-64)

SECTIONS
{
    . = 0x100000;

    .text : {
        kernel/entry.o(.text)
        *(.text*)
    }

    .rodata : {
        *(.rodata*)
        *(.data.rel.ro*)
    }

    .data : {
        *(.data*)
    }

    .bss (NOLOAD) : ALIGN(8) {
        _bss_start = .;
        *(COMMON)
        *(.bss*)
        . = ALIGN(8);
        _bss_end = .;
    }
}
