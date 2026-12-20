#include "base.h"

/* Four-state physical page map. Pages below 2 MiB contain loader/kernel state. */
enum { LOW=2*MiB/PAGE, LIMIT=1024*MiB/PAGE, RESERVED=0, FREE, HEAD, TAIL };
static uint8_t state[LIMIT];
static unsigned available,capacity,top;
typedef struct __attribute__((packed)) {uint64_t base,len;uint32_t type,attr;} Region;

void memory_init(void) {
    Region *map=(Region *)0x8000;
    unsigned count=(*(volatile uint16_t *)0x7ff0-0x8000)/sizeof(Region);
    if (!count || count>=128) panic("E820 map");
    /* Mark usable whole pages, then let reserved overlaps win. */
    for (unsigned pass=0;pass<2;pass++) {
        for (unsigned i=0;i<count;i++) {
            Region r=map[i];
            bool usable=r.type==1;
            if (!(r.attr&1) || usable==pass || !r.len || r.base>=LIMIT*PAGE) continue;
            uint64_t end=r.base+r.len;
            if (end<r.base || end>LIMIT*PAGE) end=LIMIT*PAGE;
            unsigned first=(r.base+(usable?PAGE-1:0))/PAGE;
            unsigned last=(end+(usable?0:PAGE-1))/PAGE;
            for (unsigned p=max(first,LOW);p<last;p++) state[p]=usable?FREE:RESERVED;
            if (usable && last>top) top=last;
        }
    }
    for (unsigned i=LOW;i<top;i++) if (state[i]==FREE) capacity++;
    available=capacity;
    logf("MEM E820 %u regions, %u pages\n",count,capacity);
}
uint32_t mem_total(void) {return capacity;}
uint32_t mem_free(void) {return available;}
void *pages(unsigned n) {
    if (!n || n>available) return NULL;
    unsigned run=0;
    for (unsigned i=LOW;i<top;i++) {
        run=state[i]==FREE?run+1:0;
        if (run==n) {
            unsigned first=i+1-n;
            state[first]=HEAD;
            memset(state+first+1,TAIL,n-1);
            available-=n;
            return memset((void *)(uintptr_t)(first*PAGE),0,n*PAGE);
        }
    }
    return NULL;
}
void release(void *ptr,unsigned n) {
    uintptr_t addr=(uintptr_t)ptr;
    if (!n || addr%PAGE || addr>=top*PAGE || n>top-addr/PAGE) panic("invalid free");
    unsigned first=addr/PAGE;
    if (state[first]!=HEAD || (first+n<top && state[first+n]==TAIL)) panic("wrong page span");
    for (unsigned i=1;i<n;i++) if (state[first+i]!=TAIL) panic("crossed allocation");
    memset(state+first,FREE,n);
    available+=n;
}
