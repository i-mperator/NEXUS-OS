#pragma once

// histogram.nex emits 256 packed u16 counters. Use byte loads even when
// the caller supplies the middle of an unaligned document buffer.
enum { BIN_COUNT=256, HISTOGRAM_BYTES=2*BIN_COUNT };
typedef struct {unsigned distinct,peak,count;} Histogram;

static inline unsigned bin_count(const char *data,unsigned i) {
    const unsigned char *p=(const unsigned char *)data+2*i;
    return p[0] | ((unsigned)p[1]<<8);
}

static inline Histogram histogram_summary(const char *data) {
    Histogram h={0};
    for (unsigned i=0;i<BIN_COUNT;i++) {
        unsigned n=bin_count(data,i);
        if (n) h.distinct++;
        if (n>h.count) {h.peak=i;h.count=n;}
    }
    return h;
}
