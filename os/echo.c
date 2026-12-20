#include "rom.h"
#include "ui.h"
#include "palette.h"

enum { SIZE=320*192 };
uint32_t nex_step(uint8_t *,uint8_t *,uint32_t,uint32_t,bool);
uint32_t nex_checksum(uint8_t *);
static uint8_t field[SIZE],scratch[SIZE];
static Color lut[256];
static bool loaded,custom,has_seed;
static uint32_t target_sum,seed_sum;
static int t,dir,total,stamp,law;
static uint64_t next;
static void init(void) {
    const Resource *r=rom_find(ROM_DATA,"signal.echo");
    uint8_t *signal_start=rom_open(r);
    const uint32_t *head=(const uint32_t *)signal_start;
    for (int i=0;i<256;i++) lut[i]=palette[i*3]*65536u+palette[i*3+1]*256u+palette[i*3+2];
    loaded=true;custom=false;t=0;next=0;
    if (!signal_start || r->size!=SIZE+24 || !head[2] || head[2]>240) {
        memset(field,0,SIZE);
        total=120;stamp=law=dir=0;
        target_sum=seed_sum=nex_checksum(field);
        popup("Нет сигнала. Открой свой кадр NEX");
    } else {
        total=head[2];stamp=signal_start[13];law=signal_start[12];
        memcpy(field,signal_start+24,SIZE);
        target_sum=head[5];seed_sum=head[4];
        dir=1;
    }
    has_seed=true;
    rom_drop(r,signal_start);
}
void echo_frame(const uint8_t *pixels) {
    if (!loaded) init();
    memcpy(field,pixels,SIZE);
    t=total;
    dir=stamp=0;
    custom=true;
    has_seed=false;
    target_sum=nex_checksum(field);
    print("frame 320x192  %08x",target_sum);
    open_app(ECHO);
}
bool echo_tick(void) {
    if (!loaded) init();
    if (!dir || ticks<next) return false;
    bool reverse=dir<0;
    nex_step(field,scratch,total-t+reverse,law,reverse);
    t+=dir;
    next=ticks+(t==stamp?135:4);
    if (t==0 || t==total) {
        dir=0;
        uint32_t sum=nex_checksum(field);
        if (!t && !has_seed) {seed_sum=sum;has_seed=true;}
        logf("ECHO %u %08x\n",(unsigned)t,sum);
        if (sum!=(t?target_sum:seed_sum)) popup("Эхо: ошибка расчёта");
    }
    return true;
}
void echo_key(int code) {
    if (!loaded) init();
    if (code=='0') {init();return;}
    if (code==' ') dir=dir?0:t==total?-1:1;
    if (code==KEY_LEFT || code=='r') dir=t?-1:0;
    if (code==KEY_RIGHT || code=='f') dir=t<total?1:0;
    next=0;
}
void echo_click(int x,int y) {
    if (y>=436 && y<468) {
        if (x>=30 && x<158) echo_key(' ');
        if (x>=168 && x<278) echo_key('r');
        if (custom && x>=404 && x<490) echo_key('0');
        if (x>=288 && x<398) echo_key('f');
    }
}
void echo_draw(int x,int y) {
    if (!loaded) init();
    for (int j=0;j<192;j++) for(int i=0;i<320;i++) {
        Color c=lut[field[j*320+i]];
        Color *dst=surface+(y+18+j*2)*WIDTH+x+30+i*2;
        dst[0]=dst[1]=dst[WIDTH]=dst[WIDTH+1]=c;
    }
    box(x+30,y+414,640,3,EDGE);box(x+30,y+414,640*t/total,3,AMBER);
    button(x+30,y+436,128,dir?"Пауза":"Пуск",true);
    button(x+168,y+436,110,"Назад",false);
    button(x+288,y+436,110,"Вперёд",false);
    if (custom) button(x+406,y+436,84,"Сигнал",false);
    char buf[48];
    fmt(buf,sizeof(buf),"NEX   /   %03u : %03u",(unsigned)t,(unsigned)total);
    text(x+498,y+442,MONO,MUTED,buf);
}
