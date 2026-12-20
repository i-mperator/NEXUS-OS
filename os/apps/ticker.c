#include "api.h"
int main(unsigned n) {
    if (!n || n>60) n=5;
    while (n) {
        number("countdown ",n--);
        sleep_ticks(USER_HZ);
    }
    say("timer done");
    return 0;
}
