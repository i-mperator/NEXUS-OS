#include "desktop.h"
typedef struct {unsigned sec,min,hour,day,month,year;} Clock;
static uint8_t rtc(unsigned offset) {
    out8(0x70,offset);
    return in8(0x71);
}
static unsigned decode(unsigned val,bool binary) {
    return binary?val:(val>>4)*10+(val&15);
}
static Clock read_clock(void) {
    for (unsigned retry=0;retry<16;retry++) {
        if (rtc(10)&128) continue;
        uint8_t b=rtc(11),s=rtc(0),h=rtc(4);
        bool bin=b&4;
        Clock result={decode(s,bin),decode(rtc(2),bin),decode(h&127,bin),
                      decode(rtc(7),bin),decode(rtc(8),bin),decode(rtc(9),bin)+2000};
        if (!(b&2)) result.hour=(result.hour%12)+((h&128)?12:0);
        if (s==rtc(0) && !(rtc(10)&128)) return result;
    }
    return (Clock){0};
}
bool clock_update(char *stamp,char *date) {
    static const char *month[]={"","января","февраля","марта","апреля","мая","июня",
        "июля","августа","сентября","октября","ноября","декабря"};
    Clock c=read_clock();
    if (c.month<1 || c.month>12) return false;
    char time[8];
    fmt(time,sizeof(time),"%02u:%02u",c.hour,c.min);
    if (same(time,stamp)) return false;
    copystr(stamp,8,time);
    fmt(date,48,"%u %s %u",c.day,month[c.month],c.year);
    return true;
}
