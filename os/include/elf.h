#pragma once
#include <stdint.h>
typedef struct {
    uint8_t ident[16];
    uint16_t type,machine;
    uint32_t version;
    uint64_t entry,phoff,shoff;
    uint32_t flags;
    uint16_t ehsize,phentsize,phnum,shentsize,shnum,shstrndx;
} Elf;
typedef struct {
    uint32_t type,flags;
    uint64_t offset,vaddr,paddr,filesz,memsz,align;
} Segment;
_Static_assert(sizeof(Elf)==64 && sizeof(Segment)==56,"ELF64 layout");
