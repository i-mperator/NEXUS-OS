#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>

enum { W=320,H=192,N=W*H };
uint32_t nex_step(uint8_t *,uint8_t *,uint32_t,uint32_t,bool);
uint32_t nex_dx(uint32_t,uint32_t,uint32_t);
uint32_t nex_dy(uint32_t,uint32_t,uint32_t);
static uint8_t seed[N], target[N], a[N], b[N];

static int64_t nanos(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC,&t)) abort();
    return t.tv_sec*1000000000LL+t.tv_nsec;
}

// A direct C reference scatters each pixel once using the same two velocity functions.
static void scatter(uint8_t *src,uint8_t *dst,unsigned r,unsigned law) {
    unsigned vertical[W];
    for (unsigned x=0;x<W;x++) vertical[x]=nex_dy(x,r,law);
    for (unsigned y=0;y<H;y++) {
        unsigned speed=nex_dx(y,r,law);
        for (unsigned x=0;x<W;x++) {
            unsigned next=(x+speed)%W;
            dst[((y+vertical[next])%H)*W+next]=src[y*W+x];
        }
    }
}

int main(void) {
    unsigned law=0,steps=0;
    if (scanf("%u %u",&law,&steps)!=2 || law>2 || steps>240 || !steps || getchar()!='\n') return 1;
    if (fread(seed,1,N,stdin)!=N || fread(target,1,N,stdin)!=N) return 2;
    for (int round=0;round<12;round++) {
        for (int which=0;which<2;which++) {
            int direct=(which+round)%2;
            uint8_t *src=a,*tmp=b;
            memcpy(a,seed,N);
            memset(b,0,N);
            int64_t start=nanos();
            for (unsigned r=steps;r;r--) {
                if (direct) {
                    scatter(src,tmp,r,law);
                    uint8_t *swap=src; src=tmp; tmp=swap;
                } else nex_step(src,tmp,r,law,false);
            }
            int64_t delta=nanos()-start;
            if (memcmp(src,target,N)) {
                fprintf(stderr,"mismatch on round %d, direct=%d\n",round,direct);
                return 3;
            }
            printf("%d %s %lld\n",round,direct?"direct":"nex",(long long)delta);
        }
    }
    return 0;
}
