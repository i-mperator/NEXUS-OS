#include "workshop.h"
#include "channel.h"
#include "stage.h"
#include "build.h"
#include "tracks.h"
#include "palette.h"

static const Sample samples[]={
    {"eclipse","Затмение","Графика","Силуэты гор и свет короны","eclipse.bin",1,AMBER},
    {"orbit","Орбита","Музыка","Шестнадцать тактов синтезатора",NULL,104,MINT},
    {"lens","Кольца света","Графика","Пиксельный узор из одной формулы","lens.bin",1,BLUE},
    {"fib","Фибоначчи","Числа","Последовательность и цикл while",NULL,31,0xcdabff},
    {"dunes","Дюны","Сцена","Песок, вода, ластик и камень","dunes.bin",5,0xff945b},
    {"polar","Север","Музыка","Редкие ноты в медленном темпе",NULL,76,0xacc7ff},
    {"rain","Ливень","Музыка","Два ритма в одной композиции",NULL,128,0x68dcd6},
    {"pulse","Пульс","Сцена","Кольца светятся в такт музыке","pulse.bin",0,BLUE},
    {"garden","Звёздный сад","Сцена","Восемь цветов в такт музыке","garden.bin",0,MINT},
    {"relay","Реле","Логика","Зажги все ячейки. Enter — подсказка","relay.bin",0,MINT},
    {"koi","Пруд кои","Сцена","Волны от капель, рыб и музыки","koi.bin",0,0x68dcd6},
    // F12 users can reach Glass, Harp and Beacons from End with two, one or zero Up presses.
    {"glass","Витраж","Рисунок","Нарисуй четыре кадра для обоев","glass.bin",0,0xee90b7},
    {"harp","Арфа","Дуэт","Играй по цифрам 1–8 или мышью","harp.bin",1,0xffaf74},
    {"beacons","Маяки","Сцена","Зажги три огня над водой","beacons.bin",1,AMBER},
};
const Sample *library_sample(unsigned index) {
    return index<COUNT(samples)?&samples[index]:NULL;
}
enum { ITEM_TOP=64,ITEM_H=40,ROWS=9 };
static int selected,first;
static bool documents;
static const Resource *preview;
static const uint8_t *pixels;
static const Resource *source(const char *base) {
    char name[NAME_SIZE];
    fmt(name,sizeof(name),"%s.nex",base);
    return rom_find(ROM_SOURCE,name);
}
static void drop_preview(void) {
    rom_drop(preview,(void *)pixels);
    preview=NULL;pixels=NULL;
}
void library_close(void) {
    drop_preview();
    if (documents) workshop_close();
    documents=false;
}
void library_edit(const char *base) {
    const Resource *r=source(base);
    void *data=rom_open(r);
    if (!data) {popup("Не удалось прочитать исходник");return;}
    unsigned arg=10;
    for (unsigned i=0;i<COUNT(samples);i++) if (same(base,samples[i].name)) arg=samples[i].arg;
    notes_example(base,data,r->size,arg);
    rom_drop(r,data);
}
static void choose(int id) {
    if (id<0 || id>=(int)COUNT(samples)) return;
    if (id!=selected) drop_preview();
    selected=id;
    first=clamp(first,max(0,id-ROWS+1),id);
    first=min(first,max(0,(int)COUNT(samples)-ROWS));
}
static bool direct_stage(const Sample *item) {
    return same(item->name,"glass") || same(item->name,"garden") ||
           same(item->name,"relay") || same(item->name,"koi");
}
static void run(const Sample *item,unsigned arg) {
    const Resource *r=source(item->name);
    if (!r) {console("demo: no resource");return;}
    print("NEXC  %s  (n=%u, RAM)",r->name,arg);
    if (same(item->name,"harp")) {
        int pid=channel_pair("@harp","@harmony",arg,0);
        if (pid<0) popup("Нет места для двух программ");
        else stage_expect(pid);
    } else {
        int pid=build_demo(r,arg);
        if (pid<0) popup("Нет места для новой программы");
        else if (direct_stage(item)) stage_expect(pid);
    }
}
void library_launch(const Sample *item) {
    if (!same(item->name,"harp") && !direct_stage(item)) open_app(TERM);
    run(item,item->arg);
}
void library_harp(void) {
    if (stage_loading()) {open_app(STAGE);return;}
    for (unsigned i=0;i<TASK_LIMIT;i++) {
        Task *p=tasks+i;
        if (p->window.pixels && p->origin && same(p->origin->name,"harp.nex")) {
            stage_show(p);
            return;
        }
    }
    library_demo("harp");
}
void library_demo(const char *args) {
    if (!*args) {
        for (unsigned i=0;i<COUNT(samples);i++) print("demo %s %u",samples[i].name,samples[i].arg);
        return;
    }
    char stem[NAME_SIZE];
    if (next_word(&args,stem,sizeof(stem))) {
        for (unsigned i=0;i<COUNT(samples);i++) if (same(samples[i].name,stem)) {
            unsigned arg=samples[i].arg;
            if (*args && !decimal(args,&arg)) break;
            run(&samples[i],arg);
            return;
        }
    }
    console("usage: demo [name] [argument]");
}
void library_key(int code) {
    if (code==9) {
        if (documents) library_close();
        else {drop_preview();documents=true;workshop_open();}
        return;
    }
    if (documents) {workshop_key(code);return;}
    const Sample *item=&samples[selected];
    switch (code) {
        case KEY_UP: choose(selected-1);break;
        case KEY_DOWN: choose(selected+1);break;
        case KEY_PGUP: choose(max(0,selected-ROWS));break;
        case KEY_PGDN: choose(min(COUNT(samples)-1,selected+ROWS));break;
        case KEY_HOME: choose(0);break;
        case KEY_END: choose(COUNT(samples)-1);break;
        case 13: library_launch(item);break;
        case 'e': library_edit(item->name);break;
        case 'E': library_edit(same(item->name,"harp")?"harmony":item->name);break;
    }
}
void library_document(int index,bool script) {
    open_app(LIBRARY);
    if (!documents) library_key(9);
    workshop_select(index,script);
}
void library_click(int x,int y) {
    if (y>=13 && y<45) {
        if (!documents && x>=212 && x<250) library_key(KEY_PGUP);
        if (!documents && x>=309 && x<347) library_key(KEY_PGDN);
        if (x>=414 && x<554 && documents) library_key(9);
        if (x>=562 && x<700 && !documents) library_key(9);
        return;
    }
    if (documents) {workshop_click(x,y);return;}
    if (x>=20 && x<318 && y>=ITEM_TOP && y<ITEM_TOP+ITEM_H*ROWS)
        choose(first+(y-ITEM_TOP)/ITEM_H);
    if (y>=385 && y<417) {
        if (same(samples[selected].name,"harp")) {
            if (x>=356 && x<463) library_key('e');
            if (x>=472 && x<582) library_key('E');
            if (x>=591 && x<702) library_key(13);
            return;
        }
        if (x>=356 && x<529) library_key('e');
        if (x>=541 && x<702) library_key(13);
    }
}
static void preview_draw(const Sample *item,int x,int y) {
    roundbox(x-5,y-5,330,202,9,BLACK);
    if (item->preview) {
        if (!preview) {
            preview=rom_find(ROM_DATA,item->preview);
            if (preview && (preview->size==FRAME_SIZE || preview->size==FRAME_SIZE+3*INK_COUNT))
                pixels=rom_open(preview);
        }
        if (!pixels) {center(x+160,y+83,BODY,MUTED,"Нет изображения");return;}
        for (int i=0;i<FRAME_SIZE;i++) {
            const uint8_t *table=preview->size>FRAME_SIZE && pixels[i]<INK_COUNT?pixels+FRAME_SIZE:palette;
            const uint8_t *rgb=table+pixels[i]*3;
            pixel(x+i%FRAME_W,y+i/FRAME_W,(rgb[0]<<16)|(rgb[1]<<8)|rgb[2]);
        }
    } else if (track_id(item->name)>=0) {
        const Score *s=&album[track_id(item->name)].score;
        for (unsigned i=0;i<16;i++) {
            unsigned chord=s->pattern[i];
            for (int j=0;j<8;j++) roundbox(x+9+19*i,y+9+22*j,16,19,3,
                chord&(1u<<j)?(j<4?AMBER:MINT):i%4?0x1b2533:0x26374a);
        }
    } else {
        unsigned a=0,b=1;
        for (unsigned i=0;i<12;i++) {
            unsigned t=a;a=b;b=t+b;
            roundbox(x+14+i*25,y+168-a,17,a+3,2,item->color);
        }
        text(x+15,y+17,MONO,INK,"1  1  2  3  5  8  13 ...");
    }
}
void library_draw(int x,int y,int w,int h) {
    const Sample *item=&samples[selected];
    char s[120];
    text(x+25,y+20,TITLE,INK,"Мастерская NEX");
    text(x+369,y+22,SMALL,MUTED,"Tab");
    button(x+414,y+13,140,"Примеры",!documents);
    button(x+562,y+13,138,"Текст",documents);
    box(x+24,y+55,w-48,1,EDGE);
    if (documents) {workshop_draw(x,y,h);return;}
    button(x+212,y+13,38,"←",false);
    button(x+309,y+13,38,"→",false);
    fmt(s,sizeof(s),"%u/%u",selected+1,(unsigned)COUNT(samples));
    center(x+279,y+21,SMALL,MUTED,s);
    for (int i=first;i<first+ROWS && i<(int)COUNT(samples);i++) {
        const Sample *sample=samples+i;
        int py=y+ITEM_TOP+(i-first)*ITEM_H;
        bool active=&samples[i]==item;
        if (active) roundbox(x+18,py,298,39,9,0x263445);
        roundbox(x+32,py+5,4,29,2,sample->color);
        text(x+50,py+1,BODY,active?INK:MUTED,sample->title);
        fmt(s,sizeof(s),"%s.nex",sample->name);
        text(x+50,py+20,SMALL,MUTED,s);
        text(x+228,py+11,SMALL,active?sample->color:MUTED,sample->kind);
    }
    box(x+333,y+73,1,h-134,EDGE);
    preview_draw(item,x+369,y+78);
    text(x+358,y+295,TITLE,INK,item->title);
    text(x+358,y+327,BODY,MUTED,item->summary);
    if (same(item->name,"harp")) {
        button(x+356,y+385,107,"Струны",false);
        button(x+472,y+385,110,"Аккорды",false);
        button(x+591,y+385,111,"Пуск NEX",true);
        text(x+26,y+h-30,SMALL,MUTED,"Enter   Играть      E   Код струн      Shift+E   Код аккордов      Пробел на сцене   Запись");
    } else {
        button(x+356,y+385,173,"В блокнот",false);
        button(x+541,y+385,161,"Пуск NEX",true);
        text(x+26,y+h-30,SMALL,MUTED,"Стрелки   Выбор       Enter   Запуск в памяти       E   Копия для редактирования");
    }
}
