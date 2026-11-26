ENTRY(Reset_Handler)

MEMORY
{
    FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 256K
    RAM (rw)   : ORIGIN = 0x20000000, LENGTH = 48K
}

__stack_top = ORIGIN(RAM) + LENGTH(RAM);

SECTIONS
{
    .text : {
        KEEP(*(.vectors))
        *(.text .text.*)
        *(.rodata .rodata.*)
        . = ALIGN(4);
    } > FLASH

    .smoke_status (NOLOAD) : {
        KEEP(*(.smoke_status))
    } > RAM

    .data : { *(.data .data.*) } > RAM AT > FLASH
    ASSERT(SIZEOF(.data) == 0, "Startup must initialize .data before it can be used")

    .bss (NOLOAD) : {
        . = ALIGN(4);
        __bss_start = .;
        *(.bss .bss.* COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > RAM

    ASSERT(__stack_top - __bss_end >= 256, "Insufficient stack")
}
