ENTRY(app_main)

MEMORY
{
    iram (RX) : ORIGIN = 0x40080000, LENGTH = 128K
    dram (RW) : ORIGIN = 0x3FFB0000, LENGTH = 128K
}

SECTIONS
{
    .text : {
        *(.literal .literal.*)
        *(.text .text.*)
    } > iram

    .rodata : {
        *(.rodata .rodata.*)
    } > dram

    .data : {
        *(.data .data.*)
    } > dram

    .bss : {
        *(.bss .bss.*)
    } > dram
}
