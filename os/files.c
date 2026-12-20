#include "document.h"
#include "tracks.h"
#include "art.h"

enum {FILE_ROWS=9};
static int selected,base;
static bool deleting;
static unsigned deletion_revision,drawn_revision;
static char changing[FILE_NAME];
static unsigned original_revision;

static const char *rename_file(const char *name) {
    int index=fs_find(changing);
    if (index<0 || fs_info(index)->revision!=original_revision)
        return "Файл изменился. Открой диалог заново";
    if (same(changing,name)) return NULL;
    if (fs_find(name)>=0) return "Такой файл уже есть";
    if (tab_find(name)>=0) return "Имя занято вкладкой в Блокноте";
    const char *error=fs_rename(changing,name);
    if (error) return error;
    notes_renamed(changing,original_revision,name);
    popup("Файл переименован");
    return NULL;
}
static int entries[FILE_COUNT];
static int file_list(void) {
    int n=0;
    for (unsigned i=0;i<FILE_COUNT;i++) if (fs_info(i)) entries[n++]=i;
    selected=clamp(selected,0,max(n-1,0));
    base=selected/FILE_ROWS*FILE_ROWS;
    if (deletion_revision!=fs_revision()) deleting=false;
    return n;
}
void files_reveal(int index) {
    if (card_visible() && !card_return()) return;
    int n=file_list();
    for (int i=0;i<n;i++) if (entries[i]==index) {
        deleting=false;
        selected=i;
        open_app(FILES);
        return;
    }
}
void files_draw(int x,int y,int w,int h) {
    if (card_visible()) {card_draw(x,y,w,h);return;}
    int n=file_list();
    drawn_revision=fs_revision();
    char buf[160];
    text(x+20,y+18,TITLE,INK,"Домашняя папка");
    button(x+214,y+12,68,"Имя",false);
    button(x+290,y+12,97,"Вернуть",false);
    button(x+395,y+12,78,"+ Код",false);
    button(x+481,y+12,103,"Создать",true);
    for (int j=0;j<FILE_ROWS && j+base<n;j++) {
        const File *file=fs_info(entries[j+base]);
        int py=y+59+j*34;
        bool active=j+base==selected;
        if (active) roundbox(x+14,py,w-28,32,7,0x263646);
        unsigned len=strlen(file->name);
        bool run=notes_executable(entries[j+base]);
        bool code=len>4 && same(file->name+len-4,".nex");
        bool score=!run && track_extension(file->name);
        bool art=art_extension(file->name),card=card_extension(file->name);
        if (art || card) art_thumbnail(entries[j+base],x+20,py+7);
        else if (run) {
            for (int k=0;k<12;k++) box(x+27+k,py+8+2*k/3,1,16-4*k/3,MINT);
        } else if (code) text(x+19,py+6,MONO,AMBER,"</>");
        else if (score) {
            for (int k=0;k<4;k++) {
                int height=6+((k*7+3)%13);
                roundbox(x+22+k*5,py+17-height/2,3,height,1,0xacc7ff);
            }
        } else {
            roundbox(x+25,py+7,15,18,3,BLUE);
            box(x+28,py+12,9,1,PANEL);box(x+28,py+16,6,1,PANEL);
        }
        text(x+54,py+6,MONO,INK,file->name);
        fmt(buf,sizeof(buf),"%u Б",file->size);
        text(x+332,py+6,BODY,MUTED,buf);
        text(x+429,py+6,BODY,active?AMBER:MUTED,card?"Открытка":art?"Витраж":run?"Запуск":score?"В F8":"Открыть");
        text(x+520,py+6,SMALL,RED,active && deleting?"Точно?":"Удалить");
    }
    if (!n) center(x+w/2,y+184,TITLE,MUTED,"Папка пуста");
    fmt(buf,sizeof(buf),"%s   %u / 32    R   Имя    G   Домой    Enter   Пуск",
        fs_mode()==FS_DISK?"Диск":fs_mode()==FS_RAM?"RAM":"Только чтение",(unsigned)n);
    text(x+20,y+h-34,SMALL,MUTED,buf);
    if (n) text(x+328,y+h-34,SMALL,BLUE,"T   Текст");
    if (n>FILE_ROWS) {
        button(x+422,y+h-43,42,"←",false);
        button(x+542,y+h-43,42,"→",false);
        fmt(buf,sizeof(buf),"%u / %u",base/FILE_ROWS+1,(n+FILE_ROWS-1)/FILE_ROWS);
        center(x+503,y+h-35,SMALL,MUTED,buf);
    }
}
void files_key(int code) {
    if (card_visible()) {card_keypress(code);return;}
    int n=file_list();
    if (code==KEY_DEL && n) {
        if (deleting) {
            const char *error=fs_remove(fs_info(entries[selected])->name);
            popup(error?error:"Удалено. Нажми Вернуть для отмены");
        } else deletion_revision=fs_revision();
        deleting=!deleting;
        return;
    }
    deleting=false;
    switch (code) {
    case 'g': card_open(CARD_HOME);return;
    case KEY_UP: selected--;break;
    case KEY_DOWN: selected++;break;
    case KEY_PGUP: selected-=FILE_ROWS;break;
    case KEY_PGDN: selected+=FILE_ROWS;break;
    case KEY_HOME: selected=0;break;
    case KEY_END: selected=n-1;break;
    case 13:
        if (n && (input.modifiers&CTRL)) {notes_tab(entries[selected]);break;}
        if (n && ((input.modifiers&SHIFT) || !music_file(fs_info(entries[selected])->name)))
            notes_load(entries[selected]);
        break;
    case 't':
        if (n) library_document(entries[selected],false);
        break;
    case 'n': notes_named(FILES,false);break;
    case 'c': notes_named(FILES,true);break;
    case 'r':
        if (n) {
            const File *f=fs_info(entries[selected]);
            copystr(changing,sizeof(changing),f->name);
            original_revision=f->revision;
            filename_begin(FILES,"Переименовать файл",changing,rename_file);
        }
        break;
    case 'u': {
        const char *error=fs_undo();
        popup(error?error:"Предыдущая версия восстановлена");
        break;
    }
    }
    file_list();
}
void files_click(int x,int y) {
    if (card_visible()) {card_click(x,y);return;}
    int n=file_list();
    if (drawn_revision!=fs_revision()) {popup("Папка изменилась. Выбери файл заново");return;}
    if (y>=12 && y<44) {
        if (x>=214 && x<282) files_key('r');
        if (x>=290 && x<387) files_key('u');
        if (x>=395 && x<473) files_key('c');
        if (x>=481 && x<584) files_key('n');
    } else if (x>=320 && x<408 && y>=383 && y<415) files_key('t');
    else if (n>FILE_ROWS && y>=383 && y<415) {
        if (x>=422 && x<464) files_key(KEY_PGUP);
        if (x>=542 && x<584) files_key(KEY_PGDN);
    } else if (y>=59 && y<59+FILE_ROWS*34) {
        int idx=base+(y-59)/34;
        if (idx>=n) return;
        if (selected!=idx) deleting=false;
        selected=idx;
        if (x>=510) files_key(KEY_DEL);
        else if (x>=420 || x<300) files_key(13);
        else deleting=false;
    }
}
