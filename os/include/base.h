#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#define COUNT(a) (sizeof(a)/sizeof((a)[0]))
#define KiB 1024u
#define MiB (KiB*KiB)
#define PAGE 4096u
#define HZ 100u
static inline int min(int a,int b) {return a<b?a:b;}
static inline int max(int a,int b) {return a>b?a:b;}
static inline int clamp(int x,int a,int b) {return min(max(x,a),b);}
static inline void out8(uint16_t port,uint8_t v) {__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(port));}
static inline void out16(uint16_t port,uint16_t v) {__asm__ volatile("outw %0,%1"::"a"(v),"Nd"(port));}
static inline void out32(uint16_t port,uint32_t v) {__asm__ volatile("outl %0,%1"::"a"(v),"Nd"(port));}
static inline uint8_t in8(uint16_t p) {uint8_t v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static inline uint16_t in16(uint16_t p) {uint16_t v;__asm__ volatile("inw %1,%0":"=a"(v):"Nd"(p));return v;}
static inline uint32_t in32(uint16_t p) {uint32_t v;__asm__ volatile("inl %1,%0":"=a"(v):"Nd"(p));return v;}
static inline void idle(void) {__asm__ volatile("sti;hlt;cli":::"memory");}
static inline uint64_t cycles(void) {
    uint32_t lo,hi;
    __asm__ volatile("lfence;rdtsc":"=a"(lo),"=d"(hi)::"memory");
    return lo|((uint64_t)hi<<32);
}
void *memset(void *,int,size_t);
void *memcpy(void *,const void *,size_t);
void *memmove(void *,const void *,size_t);
size_t strlen(const char *);
bool same(const char *,const char *);
bool starts(const char *,const char *);
void copystr(char *out,size_t cap,const char *src);
bool decimal(const char *,uint32_t *);
bool parse_argument(const char *text,uint32_t *value);
int fmt(char *dst,size_t cap,const char *spec,...);
void serial_init(void);
void logf(const char *spec,...);
int serial_read(void);
_Noreturn void panic(const char *);
void memory_init(void);
void *pages(unsigned n);
void release(void *ptr,unsigned n);
uint32_t mem_total(void);
uint32_t mem_free(void);
extern volatile uint64_t ticks;
uint32_t crc32(const void *src,size_t len);
