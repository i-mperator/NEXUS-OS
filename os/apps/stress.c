#include "api.h"
int main(unsigned n) {
    if (!n || n>200) n=10;
    volatile uint32_t v=1;
    for (unsigned i=0;i<n*1000000u;i++) v=v*1664525u+1013904223u;
    number("stress sum ",v);
    return 0;
}
