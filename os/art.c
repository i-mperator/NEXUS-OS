#include "art.h"
#include "offer.h"
#include "build.h"
#include "stage.h"
#include "ui.h"
#include "fs.h"

/* NXA1 stores four frames sharing 16 colors. The format has no
 * executable section, filename or offsets supplied by the file. */
_Static_assert(ART_BYTES==3144 && ART_BYTES<=STATE_SIZE,"animation layout");
bool art_extension(const char *name) {
    unsigned n=strlen(name);
    return n>4 && same(name+n-4,".nxa");
}
bool art_valid(const uint8_t *bytes,unsigned n) {
    if (!bytes || n!=ART_BYTES) return false;
    const uint8_t header[]={'N','X','A','1',ART_W,ART_H,ART_FRAMES};
    for (unsigned i=0;i<sizeof(header);i++) if (bytes[i]!=header[i]) return false;
    if (bytes[7]>2) return false;
    for (unsigned i=11;i<ART_DATA;i+=4) if (bytes[i]) return false;
    for (unsigned i=ART_DATA;i<n;i++) if (bytes[i]>=INK_COUNT) return false;
    return true;
}
bool art_builtin(const Task *p) {
    return p && p->origin && p->origin==rom_find(ROM_SOURCE,"glass.nex");
}
int art_launch(const char *name) {
    int index=fs_find(name);
    const File *file=fs_info(index);
    bool postcard=card_key(name);
    CardView card;
    if (postcard?!card_read(name,&card):
        (!file || !art_extension(name) || !art_valid(fs_data(index),file->size))) {
        logf("ART invalid %s\n",name);
        popup(postcard?"Не удалось открыть открытку NXV1":"Не удалось открыть анимацию NXA1");
        return -1;
    }
    int pid=build_demo(rom_find(ROM_SOURCE,"glass.nex"),0);
    if (pid<0 || !(postcard?offer_load_card(task_lookup(pid),&card):offer_load_art(task_lookup(pid),index))) {
        if (pid>0) kill_task(pid);
        popup("Нет места для рисунка");
        return -1;
    }
    logf("ART load=%s compiler=%u\n",name,(unsigned)pid);
    return pid;
}
bool art_open(int index) {
    const File *file=fs_info(index);
    if (!file || !art_extension(file->name)) return false;
    for (unsigned i=0;i<TASK_LIMIT;i++) {
        Task *p=tasks+i;
        if (p->window.pixels && art_builtin(p) && same(offer_name(p),file->name) && offer_current(p)) {
            stage_show(p);
            return true;
        }
    }
    int pid=art_launch(file->name);
    if (pid>0) stage_expect(pid);
    return true;
}
void art_thumbnail(int index,int x,int y) {
    const uint8_t *data=fs_data(index);
    const File *f=fs_info(index);
    CardView view;
    if (card_extension(f->name)) data=card_read(f->name,&view)?view.art:NULL;
    else if (!art_valid(data,f->size)) data=NULL;
    if (!data) {
        text(x+6,y,MONO,RED,"!");
        return;
    }
    for (unsigned j=0;j<18;j++) for (unsigned i=0;i<24;i++) {
        unsigned c=data[ART_DATA+(j*4/3)*ART_W+(i*4/3)];
        const uint8_t *rgb=data+8+4*c;
        pixel(x+i,y+j,(rgb[2]<<16)|(rgb[1]<<8)|rgb[0]);
    }
}
const char *art_help(int x,int y) {
    if (x>=100 && x<156 && y>=3 && y<43) return "Палитра     1–8   Быстрый выбор";
    if (x>=100 && x<156 && y>=45 && y<71) {
        const char *tools[]={
            "Пипетка     Возьми цвет с холста",
            "Enter     Отразить штрихи слева направо",
            "Ctrl+D     Скопировать в следующий кадр",
            "Ctrl+Z     Отменить или вернуть действие",
            "R     Очистить выбранный кадр",
            "↑ ↓     В такт музыке, медленно, быстро"
        };
        return tools[(x-100)*3/56+(y-45)/13*3];
    }
    if (y>=72 && y<96 && x>=0 && x<128) return "← →     Выбрать кадр";
    return "Пробел   Показ    Ctrl+Z   Отмена    B   На фон";
}
