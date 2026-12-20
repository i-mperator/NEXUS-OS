#pragma once
#include <stdint.h>
#include "abi.h"

static inline uint64_t call(unsigned n,uint64_t a,uint64_t b,uint64_t c) {
    uint64_t v;
    __asm__ volatile ("int $0x80":"=a"(v):"a"((uint64_t)n),"D"(a),"S"(b),"d"(c):"memory","cc");
    return v;
}
static inline void say(const char *s) {
    unsigned n=0;
    while (s[n]) n++;
    call(N_WRITE,(uintptr_t)s,n,0);
}
static inline void number(const char *prefix,unsigned v) {
    char line[80],digits[12];
    unsigned k=0,i=0;
    while (*prefix && i<64) line[i++]=*prefix++;
    do {digits[k++]='0'+v%10;v/=10;} while (v);
    while (k) line[i++]=digits[--k];
    line[i]=0;
    say(line);
}
static inline void sleep_ticks(unsigned t) {call(N_SLEEP,t,0,0);}
static inline unsigned pid(void) {return call(N_PID,0,0,0);}
