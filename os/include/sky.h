#pragma once
#include <stddef.h>
#include <stdint.h>

/* Byte 0..239 codes a small delta in green and two offsets from that
 * delta. 255 introduces an uncompressed BGR pixel. All pixels are BGRX. */
static inline int unpack_sky(const uint8_t *src,size_t bytes,uint32_t *out,size_t count) {
    uint32_t table[240],pixel=0;
    for (int v=0;v<240;v++) {
        int g=(v>>4)-7, r=g+((v>>2)&3)-2, b=g+(v&3)-2;
        table[v]=(uint32_t)(r*65536+g*256+b);
    }
    while (count--) {
        if (!bytes) return 0;
        unsigned v=*src++;
        bytes--;
        if (v<240) pixel+=table[v];
        else {
            if (v!=255 || bytes<3) return 0;
            pixel=src[0]+(src[1]<<8)+(src[2]<<16);
            src+=3;bytes-=3;
        }
        *out++=pixel;
    }
    return bytes==0;
}
