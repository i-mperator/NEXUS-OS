#include "base.h"
#include <stdarg.h>

void *memset(void *dst,int c,size_t n) {
    void *p=dst;
    __asm__ volatile("rep stosb":"+D"(p),"+c"(n):"a"((uint8_t)c):"memory");
    return dst;
}
void *memcpy(void *dst,const void *src,size_t n) {
    void *p=dst;
    size_t words=n/8,tail=n%8;
    __asm__ volatile("rep movsq":"+D"(p),"+S"(src),"+c"(words)::"memory");
    __asm__ volatile("rep movsb":"+D"(p),"+S"(src),"+c"(tail)::"memory");
    return dst;
}
void *memmove(void *dst,const void *src,size_t n) {
    if ((uintptr_t)dst<=(uintptr_t)src) return memcpy(dst,src,n);
    while (n) {
        n--;
        ((uint8_t *)dst)[n]=((const uint8_t *)src)[n];
    }
    return dst;
}
size_t strlen(const char *s) {
    size_t i=0;
    while (s[i]) i++;
    return i;
}
bool same(const char *a,const char *b) {
    while (*a && *a==*b) {a++;b++;}
    return *a==*b;
}
bool starts(const char *a,const char *b) {
    while (*b && *a==*b) {a++;b++;}
    return !*b;
}
void copystr(char *out,size_t cap,const char *src) {
    if (!cap) return;
    size_t n=strlen(src);
    if (n>=cap) n=cap-1;
    memmove(out,src,n);
    out[n]=0;
}
bool decimal(const char *p,uint32_t *dst) {
    if (!p || !*p) return false;
    uint64_t v=0;
    for (;*p;p++) {
        if (*p<'0' || *p>'9') return false;
        v=v*10+(*p-'0');
        if (v>UINT32_MAX) return false;
    }
    *dst=v;
    return true;
}
bool parse_argument(const char *text,uint32_t *value) {
    if (*text!='-') return decimal(text,value);
    uint32_t magnitude;
    if (!decimal(text+1,&magnitude) || magnitude>0x80000000u) return false;
    *value=0u-magnitude;
    return true;
}
static int format(char *d,size_t cap,const char *s,va_list args) {
    size_t n=0;
    if (!cap) return 0;
    while (*s && n+1<cap) {
        if (*s!='%') {d[n++]=*s++;continue;}
        s++;
        int width=0;
        while (*s>='0' && *s<='9') width=width*10+(*s++-'0');
        if (!*s) break;
        char spec=*s++;
        if (spec=='s') {
            const char *src=va_arg(args,const char *);
            while (*src && n+1<cap) d[n++]=*src++;
        } else if (spec=='c') d[n++]=(char)va_arg(args,int);
        else if (spec=='%') d[n++]='%';
        else {
            unsigned base=spec=='x'?16:10;
            uint64_t v=spec=='U'?va_arg(args,uint64_t):va_arg(args,uint32_t);
            if (spec=='d' && v>INT32_MAX) {
                d[n++]='-';
                v=0u-(uint32_t)v;
            }
            char b[24];
            int i=0;
            do {b[i++]="0123456789ABCDEF"[v%base];v/=base;} while (v);
            while (i<width && i<24) b[i++]='0';
            while (i && n+1<cap) d[n++]=b[--i];
        }
    }
    d[n]=0;
    return (int)n;
}
int fmt(char *dst,size_t cap,const char *spec,...) {
    va_list ap;va_start(ap,spec);
    int n=format(dst,cap,spec,ap);
    va_end(ap);
    return n;
}
enum {COM=0x3f8};
void serial_init(void) {
    out8(COM+1,0);out8(COM+3,0x80);out8(COM,1);out8(COM+1,0);
    out8(COM+3,3);out8(COM+2,0xc7);out8(COM+4,3);
}
int serial_read(void) {return in8(COM+5)&1?in8(COM):-1;}
static void uart(char c) {
    for (unsigned i=0;i<65536;i++) {
        if (in8(COM+5)&32) {out8(COM,c);return;}
    }
}
void logf(const char *spec,...) {
    char buf[512];
    va_list ap;va_start(ap,spec);
    int n=format(buf,sizeof(buf),spec,ap);
    va_end(ap);
    for (int i=0;i<n;i++) {
        if (buf[i]=='\n') uart('\r');
        uart(buf[i]);
    }
}
_Noreturn void panic(const char *reason) {
    __asm__ volatile("cli");
    logf("PANIC %s\n",reason);
    for (;;) __asm__ volatile("hlt");
}

#include "console.h"
void print(const char *spec,...) {
    char buf[256];
    va_list ap;va_start(ap,spec);
    format(buf,sizeof(buf),spec,ap);
    va_end(ap);
    console(buf);
}

uint32_t crc32(const void *src,size_t len) {
    static uint32_t table[256];
    if (!table[1]) {
        for (unsigned i=0;i<256;i++) {
            uint32_t v=i;
            for (int j=0;j<8;j++) v=(v>>1)^((0u-(v&1))&0xedb88320u);
            table[i]=v;
        }
    }
    const uint8_t *p=src;
    uint32_t v=0xffffffff;
    while (len--) v=(v>>8)^table[(v^*p++)&255];
    return ~v;
}
