/* STM32G0B1RC: 256 KB flash; RAM used up to 128 KB (valid with or without RAM parity). */
ENTRY(Reset_Handler)
MEMORY { FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 126K   /* bank 1 only */
         RAM (rwx)  : ORIGIN = 0x20000000, LENGTH = 0x1FF00 }  /* boot word lives above this */
SECTIONS {
  .isr : { KEEP(*(.isr)) } > FLASH
  .text : { *(.text*) *(.rodata*) . = ALIGN(8); } > FLASH
  .data : { _sdata = .; *(.data*) . = ALIGN(4); _edata = .; } > RAM AT > FLASH
  _sidata = LOADADDR(.data);
  .bss : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
  _estack = ORIGIN(RAM) + LENGTH(RAM);
}
