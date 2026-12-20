#include "api.h"
uint32_t nex_fib(uint32_t);
int main(unsigned n) {
    if (n>47) {say("fib expects 0..47");return 1;}
    number("fib = ",nex_fib(n));
    return 0;
}
