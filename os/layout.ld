ENTRY(start)
PHDRS {
    rx PT_LOAD FLAGS(5);
    rw PT_LOAD FLAGS(6);
}
SECTIONS {
  . = 0x10000;
  .text : { KEEP(*(.entry)) *(.text*) } :rx
  .rodata : { *(.rodata*) } :rx
  . = ALIGN(4096);
  .data : { *(.data*) } :rw
  ASSERT(. <= 0x70000, "OS kernel exceeds boot area")
  . = 0x100000;
  .bss (NOLOAD) : {
    __bss_start = .;
    *(.bss*) *(COMMON)
    __bss_end = .;
  } :rw
  ASSERT(. <= 0x200000, "OS globals overlap allocator")
  /DISCARD/ : { *(.eh_frame*) *(.note*) *(.comment*) }
}
