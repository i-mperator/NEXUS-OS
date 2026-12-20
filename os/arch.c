#include "arch.h"

_Static_assert(offsetof(Frame,cs)==144 && sizeof(Frame)==176,"trap offsets");
static uint64_t gdt[7], idt[512];
static struct __attribute__((packed)) {
    uint32_t zero;
    uint64_t rsp[3],reserved,ist[7],reserved2;
    uint16_t reserved3,iomap;
} tss;
typedef struct __attribute__((packed)) {uint16_t limit;uintptr_t base;} Descriptor;
extern uintptr_t stubs[256];
static uint8_t stack[16384] __attribute__((aligned(16)));
static uint8_t emergency[4096] __attribute__((aligned(16)));
static bool nx;
volatile uint64_t ticks;

void timer_ack(void) {
    ticks++;
    out8(0x20,0x20);
}
void kernel_trap(Frame *f) {
    if (f->vector==TIMER) {timer_ack();return;}
    logf("KERNEL trap %u error=%x rip=%08x cr2=%08x\n",
         (uint32_t)f->vector,(uint32_t)f->error,(uint32_t)f->ip,(uint32_t)fault_address());
    panic("kernel exception");
}
bool has_nx(void) {return nx;}

void arch_init(void) {
    gdt[1]=0x00af9a000000ffff;
    gdt[2]=0x00cf92000000ffff;
    gdt[3]=0x00cff2000000ffff;
    gdt[4]=0x00affa000000ffff;
    tss.rsp[0]=(uintptr_t)(stack+sizeof(stack));
    tss.ist[0]=(uintptr_t)(emergency+sizeof(emergency));
    tss.iomap=sizeof(tss);
    uintptr_t addr=(uintptr_t)&tss;
    gdt[5]=(sizeof(tss)-1) | ((addr&0xffffff)<<16) | (0x89ull<<40) | ((addr&0xff000000)<<32);
    gdt[6]=addr>>32;
    Descriptor gd={sizeof(gdt)-1,(uintptr_t)gdt};
    __asm__ volatile("lgdt %0; ltr %w1"::"m"(gd),"r"(TSS_SEL):"memory");
    for (unsigned i=0;i<256;i++) {
        uint64_t entry=stubs[i], flags=i==SYSCALL?0xee:0x8e;
        idt[2*i]=(entry&65535)|(8ull<<16)|((uint64_t)(i==8)<<32)|(flags<<40)|((entry&0xffff0000)<<32);
        idt[2*i+1]=entry>>32;
    }
    Descriptor id={sizeof(idt)-1,(uintptr_t)idt};
    __asm__ volatile("lidt %0"::"m"(id):"memory");
    unsigned a,b,c,d;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000001u));
    nx=(d&(1u<<20))!=0;
    if (nx) {
        __asm__ volatile("rdmsr":"=a"(a),"=d"(d):"c"(0xc0000080));
        __asm__ volatile("wrmsr"::"a"(a|0x800),"d"(d),"c"(0xc0000080));
    }
    __asm__ volatile("mov %%cr0,%0":"=r"(addr));
    __asm__ volatile("mov %0,%%cr0"::"r"(addr|8):"memory"); // FPU disabled for all tasks
    out8(0x20,0x11);out8(0xa0,0x11);
    out8(0x21,32);out8(0xa1,40);
    out8(0x21,4);out8(0xa1,2);
    out8(0x21,1);out8(0xa1,1);
    out8(0x21,0xfe);out8(0xa1,0xff);
    unsigned div=1193182/HZ;
    out8(0x43,0x36);out8(0x40,div&255);out8(0x40,div>>8);
    logf("ARCH GDT TSS IDT PIT=%u NX=%u\n",HZ,(unsigned)nx);
}
