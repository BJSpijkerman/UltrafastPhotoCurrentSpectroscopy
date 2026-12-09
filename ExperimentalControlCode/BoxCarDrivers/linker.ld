ENTRY(app_main)

MEMORY
{
    iram (RX) : ORIGIN = 0x40080000, LENGTH = 128K
    dram (RW) : ORIGIN = 0x3FFC0000, LENGTH = 128K
}

PHDRS
{
    iram_seg PT_LOAD;
    dram_seg PT_LOAD;
}

SECTIONS
{
    .vectors : ALIGN(1024)
    {
        _vectors_start = .;
        KEEP(*(.vectors))
        . = ALIGN(16);
        _vectors_end = .;
    } > iram :iram_seg

    .text : ALIGN(4)
    {
        _text_start = .;
        *(.literal .literal.*)
        *(.text .text.*)
        . = ALIGN(4);
        _text_end = .;
    } > iram :iram_seg

    .rodata : ALIGN(4)
    {
        _rodata_start = .;
        *(.rodata .rodata.*)
        . = ALIGN(4);
        _rodata_end = .;
    } > dram :dram_seg

    .data : ALIGN(4)
    {
        _data_start = .;
        *(.data .data.*)
        . = ALIGN(4);
        _data_end = .;
    } > dram :dram_seg

    .bss (NOLOAD) : ALIGN(4)
    {
        _bss_start = .;
        *(.bss .bss.*)
        *(COMMON)
        . = ALIGN(4);
        _bss_end = .;
    } > dram :dram_seg
}
