/* Based on the ch32fun linker layout, distributed under the MIT license.
 * See third_party/ch32fun/LICENSE for the upstream notices and license terms.
 * Link the H417, V467 and X315 loaders entirely within their replaceable system regions.
 * The environment selects the region and entry point through linker flags.
 */
ENTRY(InterruptVector)

MEMORY
{
    FLASH (rx) : ORIGIN = DEFINED(__ch32uf2_h417) ? 0 : 0x1fff8000,
                 LENGTH = DEFINED(__ch32uf2_h417) ? 56K - 4 : 28K - 4
    UF2_MARKER (rx) : ORIGIN = ORIGIN(FLASH) + LENGTH(FLASH), LENGTH = 4
    ITCM (xrw) : ORIGIN = 0x200a0000, LENGTH = DEFINED(__ch32uf2_h417) ? 128K : 0
    DTCM (xrw) : ORIGIN = 0x200c0000, LENGTH = DEFINED(__ch32uf2_h417) ? 256K : 0
    RAM (xrw) : ORIGIN = DEFINED(__ch32uf2_h417) ? 0x20100000 : 0x20000000,
                LENGTH = DEFINED(__ch32uf2_h417) ? 512K - 8 : DEFINED(__ch32uf2_x315) ? 64K - 16 : 136K - 16
}

ASSERT(DEFINED(__ch32uf2_h417) + DEFINED(__ch32uf2_v467) + DEFINED(__ch32uf2_x315) == 1,
       "Select exactly one CH32UF2 system region")

SECTIONS
{
  .init :
  {
   _sinit = .;
   . = ALIGN(4);
   KEEP(*(.uf2_entry))
   . = ALIGN(1024);
   KEEP(*(SORT_NONE(.init)))
   . = ALIGN(4);
   _einit = .;
  } >FLASH AT>FLASH
  .itcmalign :
  {
   . = ALIGN(4);
   PROVIDE(_itcm_lma = .);
  } >FLASH AT>FLASH
  .itcm :
  {
   . = ALIGN(4);
   PROVIDE(_itcm_vma_start = .);
   *(.itcm*)
   . = ALIGN(4);
   PROVIDE(_itcm_vma_end = .);
  } >ITCM AT>FLASH
  .dtcmalign :
  {
   . = ALIGN(4);
   PROVIDE(_dtcm_lma = .);
  } >FLASH AT>FLASH
  .dtcm :
  {
   . = ALIGN(4);
   PROVIDE(_dtcm_vma_start = .);
   *(.dtcm*)
   . = ALIGN(4);
   PROVIDE(_dtcm_vma_end = .);
  } >DTCM AT>FLASH
  .text :
  {
   . = ALIGN(4);
   *(.text)
   *(.text.*)
   *(.rodata)
   *(.rodata*)
   *(.gnu.linkonce.t.*)
   . = ALIGN(4);
  } >FLASH AT>FLASH
  .fini :
  {
   KEEP(*(SORT_NONE(.fini)))
   . = ALIGN(4);
  } >FLASH AT>FLASH
  PROVIDE( _etext = . );
  PROVIDE( _eitcm = . );
  .preinit_array :
  {
   PROVIDE_HIDDEN (__preinit_array_start = .);
   KEEP (*(.preinit_array))
   PROVIDE_HIDDEN (__preinit_array_end = .);
  } >FLASH AT>FLASH
  .init_array :
  {
   PROVIDE_HIDDEN (__init_array_start = .);
   KEEP (*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*)))
   KEEP (*(.init_array EXCLUDE_FILE (*crtbegin.o *crtbegin?.o *crtend.o *crtend?.o ) .ctors))
   PROVIDE_HIDDEN (__init_array_end = .);
  } >FLASH AT>FLASH
  .fini_array :
  {
   PROVIDE_HIDDEN (__fini_array_start = .);
   KEEP (*(SORT_BY_INIT_PRIORITY(.fini_array.*) SORT_BY_INIT_PRIORITY(.dtors.*)))
   KEEP (*(.fini_array EXCLUDE_FILE (*crtbegin.o *crtbegin?.o *crtend.o *crtend?.o ) .dtors))
   PROVIDE_HIDDEN (__fini_array_end = .);
  } >FLASH AT>FLASH
  .ctors :
  {
   KEEP (*crtbegin.o(.ctors))
   KEEP (*crtbegin?.o(.ctors))
   KEEP (*(EXCLUDE_FILE (*crtend.o *crtend?.o ) .ctors))
   KEEP (*(SORT(.ctors.*)))
   KEEP (*(.ctors))
  } >FLASH AT>FLASH
  .dtors :
  {
   KEEP (*crtbegin.o(.dtors))
   KEEP (*crtbegin?.o(.dtors))
   KEEP (*(EXCLUDE_FILE (*crtend.o *crtend?.o ) .dtors))
   KEEP (*(SORT(.dtors.*)))
   KEEP (*(.dtors))
  } >FLASH AT>FLASH
  .dalign :
  {
   . = ALIGN(4);
   PROVIDE(_data_vma = .);
  } >RAM AT>FLASH
  .dlalign :
  {
   . = ALIGN(4);
   PROVIDE(_data_lma = .);
  } >FLASH AT>FLASH
  .data :
  {
   . = ALIGN(4);
   __global_pointer$ = . + 0x3fc;
   *(.gnu.linkonce.r.*)
   *(.data .data.*)
   *(.uf2_flash)
   *(.gnu.linkonce.d.*)
   . = ALIGN(8);
   *(.sdata .sdata.*)
   *(.sdata2*)
   *(.gnu.linkonce.s.*)
   . = ALIGN(8);
   *(.srodata.cst16)
   *(.srodata.cst8)
   *(.srodata.cst4)
   *(.srodata.cst2)
   *(.srodata .srodata.*)
   . = ALIGN(4);
   PROVIDE( _edata = .);
  } >RAM AT>FLASH
  .noinit (NOLOAD) :
  {
   . = ALIGN(4);
   *(.noinit*)
   . = ALIGN(4);
  } >RAM
  .bss :
  {
   . = ALIGN(4);
   PROVIDE( _sbss = .);
   *(.sbss*)
   *(.gnu.linkonce.sb.*)
   *(.bss*)
   *(.gnu.linkonce.b.*)
   *(COMMON*)
   . = ALIGN(4);
   PROVIDE( _ebss = .);
  } >RAM
  PROVIDE( _end = _ebss);
  PROVIDE( end = . );
  PROVIDE(_eusrstack = ORIGIN(RAM) + LENGTH(RAM));
  ASSERT(_ebss + 2048 <= _eusrstack, "CH32UF2 requires 2 KiB of stack space")
  PROVIDE(_v3f_stack = _eusrstack);
  PROVIDE( _v5f_stack = ORIGIN(DTCM) + LENGTH(DTCM));
  /DISCARD/ : {
   *(.note .note.*)
   *(.eh_frame .eh_frame.*)
   *(.comment .comment.*)
   *(.ARM.extab* .gnu.linkonce.armextab.*)
   *(.ARM.exidx*)
  }
    .uf2_marker : { KEEP(*(.uf2_marker)) } >UF2_MARKER
    ASSERT(SIZEOF(.uf2_marker) == 4, "CH32UF2 marker must be one word")

  .tdata : ALIGN(16)
  {
    __tdata_start = .;
    *(.tdata .tdata.* .gnu.linkonce.td.*)
    __tdata_end = .;
  } >FLASH
  .tbss (NOLOAD) : ALIGN(16)
  {
    __tbss_start = .;
    *(.tbss .tbss.* .gnu.linkonce.tb.* .tcommon)
    __tbss_end = .;
  } >FLASH
  __tdata_source = LOADADDR(.tdata);
  __tdata_size = SIZEOF(.tdata);
  __tbss_offset = ADDR(.tbss) - ADDR(.tdata);
  __tbss_size = SIZEOF(.tbss);
  __tls_align = MAX(16, MAX(ALIGNOF(.tdata), ALIGNOF(.tbss)));
  __tls_size = ALIGN(__tbss_offset + __tbss_size, __tls_align);

  ASSERT(__tls_align <= 16, "Picolibc TLS alignment exceeds 16 bytes")
  ASSERT(__tls_size <= 64, "CH32UF2 TLS exceeds 64 bytes")
  ASSERT(DEFINED(__ch32uf2_h417) || __tls_size == 0, "V467 CH32UF2 requires single-threaded libc")
}
