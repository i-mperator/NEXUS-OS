#include "ui.h"
#include "fs.h"

/* A confirmation applies only to the exact view that requested it. */
static int slot;
static enum {BROWSE,NAME,RESTORE,DELETE} mode;
static unsigned revision,sequence;
static char label[FILE_NAME];
void vault_cancel(void) {mode=BROWSE;label[0]=0;}
static bool outdated(void) {
    return mode!=BROWSE && (revision!=fs_revision() || sequence!=fs_snapshot_changes());
}
static bool occupied(const Snapshot *s) {return s->name[0] || s->broken;}
static void pick(int next) {
    vault_cancel();
    slot=clamp(next,0,SNAP_COUNT-1);
}
static void finish(const char *error,const char *success) {
    if (!error) vault_cancel();
    popup(error?error:success);
}
void vault_key(int key) {
    if (fs_mode()!=FS_DISK) {popup("Подключи доступный для записи диск Home");return;}
    if (outdated()) {vault_cancel();popup("Папка изменилась. Выбери действие снова");return;}
    const Snapshot *s=fs_snapshot(slot);
    if (key==KEY_UP || key==KEY_DOWN) {pick(slot+(key==KEY_UP?-1:1));return;}
    if (mode==NAME) {
        size_t n=strlen(label);
        if (key==8 && n) label[n-1]=0;
        if (key==13) {
            char automatic[FILE_NAME];
            fmt(automatic,sizeof(automatic),"Home-%u",fs_revision());
            finish(fs_capture(slot,n?label:automatic),"Снимок сохранён");
        }
        if (n+1<sizeof(label) && ((key>='a' && key<='z') || (key>='A' && key<='Z') ||
              (key>='0' && key<='9') || key=='-' || key=='_' || (key=='.' && n))) {
            label[n]=key;label[n+1]=0;
        }
        return;
    }
    if (mode==RESTORE || mode==DELETE) {
        if (key=='y') {
            if (mode==DELETE) finish(fs_forget(slot),"Место освобождено");
            else finish(fs_restore(slot),"Папка восстановлена. Для отмены нажми F2 и U");
        } else if (key=='n') vault_cancel();
        return;
    }
    revision=fs_revision();
    sequence=fs_snapshot_changes();
    if (key==KEY_DEL && occupied(s)) mode=DELETE;
    if (key==13) {
        if (s->broken) {popup("Снимок повреждён");return;}
        if (notes_dirty()) {popup("Сначала сохрани правки в блокноте");return;}
        mode=occupied(s)?RESTORE:NAME;
    }
}
void vault_click(int x,int y) {
    if (y>=91 && y<347 && x>=22 && x<654) {
        int row=(y-91)/64;
        pick(row);
        return;
    }
    if (y<396 || y>=428) return;
    if (x>=484 && x<652) vault_key(mode==RESTORE || mode==DELETE?'y':13);
    if (x>=348 && x<474) {
        if (mode==BROWSE) vault_key(KEY_DEL);else vault_cancel();
    }
}
void vault_draw(int x,int y,int w,int h) {
    if (outdated()) vault_cancel();
    char buf[128];
    unsigned bytes=0,n=0;
    for (unsigned i=0;i<FILE_COUNT;i++) if (fs_info(i)) {bytes+=fs_info(i)->size;n++;}
    text(x+24,y+17,TITLE,INK,"История Home");
    fmt(buf,sizeof(buf),"Версия %u     Файлов %u     %u Б",fs_revision(),n,bytes);
    text(x+25,y+49,SMALL,MUTED,buf);
    for (int i=0;i<32;i++)
        roundbox(x+w-247+i*7,y+30,4,22,2,fs_info(i)?MINT:EDGE);
    box(x+25,y+77,w-50,1,EDGE);
    box(x+49,y+120,2,193,EDGE);
    for (int i=0;i<SNAP_COUNT;i++) {
        const Snapshot *s=fs_snapshot(i);
        int py=y+91+i*64;
        bool active=i==slot;
        if (active) roundbox(x+22,py,w-44,58,11,0x243241);
        Color tone=s->broken?RED:active?AMBER:s->name[0]?MINT:MUTED;
        circle(x+50,py+29,15,tone);
        circle(x+50,py+29,13,active?0x243241:PANEL);
        fmt(buf,sizeof(buf),"%u",i+1);
        center(x+50,py+19,MONO,tone,buf);
        if (!occupied(s) || s->broken) {
            text(x+82,py+19,BODY,tone,s->broken?"Повреждённый снимок":"Свободное место");
            continue;
        }
        text(x+82,py+8,MONO,INK,s->name);
        fmt(buf,sizeof(buf),"Версия %u    Файлов %u",s->revision,s->files);
        text(x+82,py+31,SMALL,MUTED,buf);
        fmt(buf,sizeof(buf),"%u Б",s->bytes);
        text(x+434-text_width(SMALL,buf),py+21,SMALL,MUTED,buf);
        roundbox(x+451,py+26,172,6,3,BLACK);
        int fill=s->bytes*172/SNAP_BYTES;
        if (fill) roundbox(x+451,py+26,max(fill,6),6,3,tone);
    }
    const Snapshot *s=fs_snapshot(slot);
    box(x+25,y+357,w-50,1,EDGE);
    if (fs_mode()!=FS_DISK) {
        text(x+25,y+382,BODY,RED,"Снимки доступны при записи на диск Home");
        return;
    }
    if (mode==NAME) {
        text(x+25,y+370,SMALL,MUTED,"Название латиницей. Пустое поле даст снимку имя по номеру версии.");
        roundbox(x+24,y+396,298,32,8,BLACK);
        text(x+36,y+402,MONO,INK,label);
        box(x+36+9*strlen(label),y+403,2,18,AMBER);
    } else {
        const char *hint=mode==RESTORE?"Заменить содержимое Home? Отмена доступна до следующей записи.":
            mode==DELETE?"Удалить этот снимок без возможности восстановления?":
            "Стрелки   Выбор       Enter   Действие       Del   Удалить";
        text(x+25,y+370,SMALL,mode==BROWSE?MUTED:RED,hint);
        if (mode==BROWSE) text(x+25,y+403,SMALL,MUTED,"До 125 КиБ в каждом снимке");
    }
    if (mode!=BROWSE || occupied(s))
        button(x+348,y+396,126,mode==BROWSE?"Удалить":"Отмена",false);
    if (!s->broken || mode==DELETE)
        button(x+484,y+396,168,mode==NAME?"Сохранить":mode!=BROWSE?"Да  (Y)":
               occupied(s)?"Восстановить":"Создать",true);
    (void)h;
}
