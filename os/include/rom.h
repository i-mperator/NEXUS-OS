#pragma once
#include "base.h"
enum Kind {ROM_PROGRAM,ROM_SOURCE,ROM_DATA,ROM_CARD,ROM_LIBRARY};
typedef struct {
    const char *name;
    enum Kind kind;
    unsigned sector,size;
    uint32_t checksum;
} Resource;
extern const Resource resources[];
const Resource *rom_find(enum Kind type,const char *name);
void *rom_open(const Resource *r);
void rom_drop(const Resource *r,void *data);
