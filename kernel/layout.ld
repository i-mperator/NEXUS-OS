ENTRY(start)
SECTIONS {
  . = 0x10000;
  .text : { KEEP(*(.entry)) *(.text*) }
  .rodata : { *(.rodata*) }
  .data : { *(.data*) }
  .bss : { *(.bss*) *(COMMON) }
  ASSERT(. <= 0x18000, "kernel would overlap capsule")
  ASSERT(SIZEOF(.bss) == 0, "boot code does not clear bss")
  /DISCARD/ : { *(.eh_frame*) *(.note*) *(.comment*) }
}
