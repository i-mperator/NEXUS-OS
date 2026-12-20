#pragma once
#include "base.h"

enum { KCODE=8,KDATA=16,UDATA=27,UCODE=35,TSS_SEL=40,TIMER=32,SYSCALL=128 };
typedef struct {
    uint64_t r15,r14,r13,r12,r11,r10,r9,r8,rdi,rsi,rbp,rbx,rdx,rcx,rax;
    uint64_t vector,error,ip,cs,flags,sp,ss;
} Frame;
void arch_init(void);
bool has_nx(void);
Frame *arch_run(Frame *next,uintptr_t root);
void timer_ack(void);
static inline uintptr_t fault_address(void) {
    uintptr_t addr;
    __asm__ volatile("mov %%cr2,%0":"=r"(addr));
    return addr;
}
static inline void interrupts_on(void) {__asm__ volatile("sti":::"memory");}
static inline void interrupts_off(void) {__asm__ volatile("cli":::"memory");}
