ENTRY(_start)

MEMORY
{
  ROM (rx)   : ORIGIN = 0x80000000, LENGTH = 512K
  RAM (rwx)  : ORIGIN = 0x00001000, LENGTH = 20K
  VRAM (rw)  : ORIGIN = 0xC0800000, LENGTH = 64K
}

SECTIONS
{
   .text :  {
    *(.startup*)
    *(.text*)
    *(.rodata*)
   } > ROM

  /* .data section similarly: load right after .text in ROM */
  .data :  {
    _data_start = .;
    *(.data*)
    _data_end = .;
  } > RAM AT > ROM

  .bss : {
    _bss_start = .;
    *(.bss*)
    *(COMMON)
    _bss_end = .;
  } > RAM

 
  _data_load = LOADADDR(.data);

  _stack_top = ORIGIN(RAM) + LENGTH(RAM);
  _stack_bottom = _stack_top - 4K;

  _vram_start = ORIGIN(VRAM);
  _end = .;
}
