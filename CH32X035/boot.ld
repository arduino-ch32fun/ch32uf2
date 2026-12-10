ENTRY(InterruptVector)

MEMORY
{
    FLASH (rx) : ORIGIN = 0, LENGTH = 3328
    RAM (xrw) : ORIGIN = 0x20000000, LENGTH = 20K
}

SECTIONS
{
    .init : { KEEP(*(.init)) } > FLASH
    .text : { *(.text*) *(.rodata*) *(.srodata*) . = ALIGN(4); } > FLASH
    .data :
    {
        _data_vma = .;
        __global_pointer$ = . + 0x400;
        *(.data*)
        *(.ramtext*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH
    _data_lma = LOADADDR(.data);
    .bss (NOLOAD) :
    {
        _sbss = .;
        *(.bss*) *(.sbss*) *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM
    .vectors (NOLOAD) : ALIGN(1024)
    {
        _usb_vectors = .;
        . += 55 * 4;
        _usb_vectors_end = .;
    } > RAM
    .uf2_marker ORIGIN(FLASH) + LENGTH(FLASH) - 4 :
    {
        KEEP(*(.uf2_marker))
    } > FLASH
    _eusrstack = ORIGIN(RAM) + LENGTH(RAM) - 16;
    ASSERT(LOADADDR(.data) + SIZEOF(.data) <= ADDR(.uf2_marker), "CH32X035 CH32UF2 exceeds the system boot region")
    ASSERT(SIZEOF(.uf2_marker) == 4, "CH32X035 CH32UF2 marker must be one word")
}
