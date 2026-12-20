#include "rom.h"
#include "fs.h"
#include "audio.h"

/* This table is generated at build time. The disk cannot supply pointers,
 * offsets or lengths to the loader. No writable interface exists. */
const Resource resources[]={
#include "os/rom.inc"
    {0}
};
const Resource *rom_find(enum Kind type,const char *name) {
    for (const Resource *r=resources;r->name;r++)
        if (r->kind==type && same(r->name,name)) return r;
    return NULL;
}
static unsigned span(const Resource *r) {return (r->size+PAGE-1)/PAGE;}
void rom_drop(const Resource *r,void *data) {
    if (data) release(data,span(r));
}
void *rom_open(const Resource *r) {
    if (!r) return NULL;
    unsigned sectors=(r->size+511)/512;
    if (r->sector<1024 || r->sector>=16384 || sectors>16384-r->sector) return NULL;
    uint8_t *data=pages(span(r));
    if (!data) return NULL;
    for (unsigned i=0;i<sectors;i+=128) {
        if (!boot_read(r->sector+i,data+i*512,min(128,sectors-i))) goto bad;
        audio_service();
    }
    unsigned n=r->size;
    if (r->kind==ROM_CARD) {
        uint32_t suffix;
        if (n<4) goto bad;
        n-=4;
        memcpy(&suffix,data+n,4);
        if (suffix!=r->checksum) goto bad;
    }
    if (crc32(data,n)==r->checksum) return data;
bad:
    logf("ROM unreadable %s\n",r->name);
    rom_drop(r,data);
    return NULL;
}
