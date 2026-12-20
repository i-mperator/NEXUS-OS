#include <stdint.h>
#include <stdbool.h>
#include "palette.h"

enum { W = 320, N = 61440, COM = 0x3f8 };
typedef struct {
    uint32_t magic, version, horizon;
    uint8_t law, stamp;
    uint16_t header_sum;
    uint32_t seed_sum, target_sum;
    uint8_t seed[N];
} Capsule;

static const Capsule *const disk = (const Capsule *)0x18000;
static uint8_t *const field = (uint8_t *)0x30000;
static uint8_t *const scratch = (uint8_t *)0x40000;
static volatile uint8_t *const video = (volatile uint8_t *)0xa0000;
uint32_t nex_step(uint8_t *, uint8_t *, uint32_t, uint32_t, bool);
uint32_t nex_checksum(uint8_t *);

static inline void out(uint16_t port, uint8_t data) {
    __asm__ volatile ("outb %0,%1" :: "a"(data),"Nd"(port));
}
static inline uint8_t in(uint16_t port) {
    uint8_t x;
    __asm__ volatile ("inb %1,%0" : "=a"(x) : "Nd"(port));
    return x;
}
static uint16_t header_sum(void) {
    const uint8_t *bytes=(const uint8_t *)disk;
    unsigned a=0, b=0;
    for (unsigned i=0; i<24; i++) {
        if (i==14 || i==15) continue;
        a=(a+bytes[i])%255;
        b=(b+a)%255;
    }
    return (b<<8)|a;
}
static void put(char c) {
    for (unsigned i=0; i<65536; i++) {
        if (in(COM+5)&32) { out(COM,c); break; }
    }
}
static void report(const char *msg, uint32_t sum) {
    while (*msg) put(*msg++);
    for (int i=28; i>=0; i-=4) put("0123456789ABCDEF"[(sum>>i)&15]);
    put('\r'); put('\n');
}
static void show(uint32_t t) {
    for (unsigned i=0; i<N; i++) video[i+4*W]=field[i];
    unsigned progress = W*t/disk->horizon;
    for (unsigned i=0; i<W; i++) {
        video[W*198+i] = i<progress ? 255 : 14;
        video[W*199+i] = video[W*198+i];
    }
}
static void fail(uint32_t value) {
    report("FAIL ",value);
    for (int i=0; i<64000; i++) video[i]=140;
    for (;;) __asm__ volatile("hlt");
}
// Only IRQ0 is unmasked. The PS/2 buffer is polled on each tick.
__attribute__((interrupt))
static void timer(void *frame) {
    (void)frame;
    out(0x20,0x20);
}
static void init_timer(void) {
    struct __attribute__((packed)) { uint16_t limit; uint64_t base; } idtr={4095,0x5000};
    uint64_t *idt=(uint64_t *)0x5000;
    for (unsigned i=0; i<512; i++) idt[i]=0;
    uint64_t addr=(uint64_t)timer;
    idt[64]=(addr&0xffff) | (8ull<<16) | (0x8eull<<40) | ((addr&0xffff0000)<<32);
    idt[65]=addr>>32;
    __asm__ volatile ("lidt %0" :: "m"(idtr) : "memory");
    out(0x20,0x11); out(0xa0,0x11);
    out(0x21,32); out(0xa1,40);
    out(0x21,4); out(0xa1,2);
    out(0x21,1); out(0xa1,1);
    out(0x21,0xfe); out(0xa1,0xff);
    out(0x43,0x36);
    out(0x40,39773&255);
    out(0x40,39773>>8);
}
__attribute__((section(".entry")))
void start(void) {
    out(COM+1,0); out(COM+3,0x80);
    out(COM,1); out(COM+1,0); out(COM+3,3); out(COM+4,3);
    out(0x3c8,0);
    for (unsigned i=0; i<sizeof(palette); i++) out(0x3c9,palette[i]>>2);
    report("NEXUS x86_64 / ECHO v",disk->version);
    if (disk->magic!=0x4f484345 || disk->version!=1 || disk->law>2 ||
        disk->horizon<1 || disk->horizon>240 || disk->header_sum!=header_sum() || disk->stamp>=disk->horizon) fail(disk->magic);
    for (int i=0; i<N; i++) field[i]=disk->seed[i];
    uint32_t sum=nex_checksum(field);
    if (sum!=disk->seed_sum) fail(sum);
    report("SEED ",sum);
    uint32_t t=0;
    int direction=1, hold=0;
    show(0);
    init_timer();
    for (;;) {
        __asm__ volatile("sti; hlt; cli" ::: "memory");
        int step=0;
        while (in(0x64)&1) {
            switch (in(0x60)) {
                case 0x39: direction=direction ? 0 : (t==disk->horizon ? -1 : 1); break;
                case 0x13: direction=-1; break; // R
                case 0x21: direction=1; break;  // F
                case 0x4b: direction=0; step=-1; break;
                case 0x4d: direction=0; step=1; break;
            }
        }
        if (hold && !step && direction) {
            --hold;
            continue;
        }
        hold=0;
        if (!step) step=direction;
        if ((step<0 && t==0) || (step>0 && t==disk->horizon)) direction=0;
        else if (step) {
            bool back=step<0;
            nex_step(field,scratch,disk->horizon-t+back,disk->law,back);
            t+=step;
            if (t==0 || t==disk->horizon) {
                direction=0;
                sum=nex_checksum(field);
                if (sum!=(t ? disk->target_sum : disk->seed_sum)) fail(sum);
                report(t ? "FOCUS " : "REWIND ",sum);
            }
            if (t && t==disk->stamp) {
                report("LETTER ",nex_checksum(field));
                hold=42;
            }
            show(t);
        }
    }
}
