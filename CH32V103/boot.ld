ENTRY(InterruptVector)

__RAM_SIZE = DEFINED(__ram_size) ? __ram_size : 20K;

MEMORY {
    FLASH (rx) : ORIGIN = 0, LENGTH = 2048
    RAM (xrw) : ORIGIN = 0x20000000, LENGTH = __RAM_SIZE
}

SECTIONS {
    .init : { KEEP(*(.init)) } > FLASH
    .text : { *(.text*) *(.rodata*) *(.srodata*) } > FLASH
    .data : {
        _data_vma = .;
        __global_pointer$ = . + 0x400;
        *(.data*) *(.ramtext*)
        _edata = .;
    } > RAM AT > FLASH
    _data_lma = LOADADDR(.data);
    .bss (NOLOAD) : {
        _sbss = .;
        *(.bss*) *(.sbss*) *(COMMON)
        _ebss = .;
    } > RAM
    _ebss_gp = _ebss - __global_pointer$;
    _loader_end = LOADADDR(.data) + SIZEOF(.data);
    .uf2_marker ORIGIN(FLASH) + LENGTH(FLASH) - 4 : { KEEP(*(.uf2_marker)) } > FLASH
    _eusrstack = ORIGIN(RAM) + LENGTH(RAM) - 8;
    ASSERT(_loader_end <= ADDR(.uf2_marker), "CH32V103 CH32UF2 exceeds the 2 KiB system boot region")
    ASSERT(SIZEOF(.uf2_marker) == 4, "CH32V103 CH32UF2 marker must be one word")
    ASSERT((_ebss_gp + 2048) <= 4095, "CH32V103 BSS clear bound is out of range")
}
