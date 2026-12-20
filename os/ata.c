#include "fs.h"

/* PC primary slave only. No path to the boot disk or arbitrary LBAs from userspace. */
enum { DATA=0x1f0, NUM=0x1f2, LO, MID, HI, DRIVE, STATUS, ALT=0x3f6 };
enum { BUSY=0x80, DRQ=8, ERROR=1, DF=32 };
static bool online;
static void delay(void) {
    for (int i=0;i<4;i++) (void)in8(ALT);
}
static bool ready(bool drq) {
    /* TCG can poll much faster than the host completes a delayed sector
       or cache flush. Use the PIT when available, and retain a hard poll
       limit for early boot and callers running with interrupts masked. */
    const uint64_t start=ticks;
    for (unsigned i=0;i<2000000u;i++) {
        uint8_t v=in8(STATUS);
        if (!v || v==255) return false;
        if (!(v&BUSY)) {
            if (v&(ERROR|DF)) return false;
            if (!drq || v&DRQ) return true;
        }
        if ((i&255u)==255u && ticks-start>=HZ) break;
    }
    logf("ATA timeout waiting for %s\n",drq?"data":"ready");
    return false;
}
bool ata_probe(void) {
    out8(ALT,2);
    out8(DRIVE,0xf0);
    delay();
    out8(NUM,0);out8(LO,0);out8(MID,0);out8(HI,0);
    out8(STATUS,0xec);
    delay();
    if (!ready(true)) return false;
    uint16_t data[256];
    for (int i=0;i<256;i++) data[i]=in16(DATA);
    unsigned count=data[60]|((unsigned)data[61]<<16);
    online=(data[49]&512) && count==DISK_SECTORS;
    return online;
}
static bool transfer(unsigned lba,void *buf,unsigned count,bool write,bool home) {
    unsigned limit=home?DISK_SECTORS:16384;
    if ((home?!online:write) || !count || count>128 || lba>=limit || count>limit-lba) return false;
    out8(DRIVE,home?0xf0:0xe0);
    delay();
    if (!ready(false)) return false;
    out8(NUM,count);
    out8(LO,lba);out8(MID,lba>>8);out8(HI,lba>>16);
    out8(STATUS,write?0x30:0x20);
    uint8_t *cursor=buf;
    for (unsigned i=0;i<count;i++) {
        delay();
        if (!ready(true)) return false;
        size_t n=256;
        if (write) __asm__ volatile ("rep outsw":"+S"(cursor),"+c"(n):"d"(DATA):"memory");
        else __asm__ volatile ("rep insw":"+D"(cursor),"+c"(n):"d"(DATA):"memory");
    }
    delay();
    if (!ready(false)) return false;
    if (write) {
        out8(STATUS,0xe7);
        delay();
        if (!ready(false)) return false;
    }
    return true;
}
bool ata_read(unsigned lba,void *buf,unsigned sectors) {return transfer(lba,buf,sectors,false,true);}
bool ata_write(unsigned lba,const void *buf,unsigned sectors) {return transfer(lba,(void *)buf,sectors,true,true);}

bool boot_read(unsigned lba,void *buf,unsigned count) {
    uint8_t *dst=buf;
    while(count) {
        unsigned n=min(count,128);
        if (!transfer(lba,dst,n,false,false)) return false;
        dst+=512*n;
        lba+=n;
        count-=n;
    }
    return true;
}
