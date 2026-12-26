#include "quick.h"
#include "evaluate.h"
#include "workshop.h"
#include "ambient.h"
#include "tracks.h"
#include "stage.h"
#include "art.h"

/* Search only names and titles. Keep the identity seen by the user until
 * activation. No lookup, redraw, or keyboard navigation runs a Home file. */
enum KindOfHit {APP,SAMPLE,HOME,ACTION};
typedef struct {enum KindOfHit kind;int id,rank;} Hit;
enum Action {CALCULATE,PULSE,NEXT,PLAY_ALL,DAWN,AURORA,BIRDS,DUNES,BEACONS,GARDEN,KOI,POSTCARD};
static const struct {const char *name,*alias,*hint;int icon;} actions[]={
    [CALCULATE]={"Калькулятор","calc","Вычислить выражение на NEX",LIBRARY},
    [PULSE]={"Пульс на фон","pulse wallpaper","Живые обои в такт музыке",MUSIC},
    [NEXT]={"Следующая мелодия","next","Переключить трек",MUSIC},
    [PLAY_ALL]={"Весь альбом","album","Чередовать три композиции",MUSIC},
    [DAWN]={"Рассвет","dawn","Обои рабочего стола",SETTINGS},
    [AURORA]={"Сияние","aurora","Обои рабочего стола",SETTINGS},
    [BIRDS]={"Стая на фон","flock wallpaper","Живые обои",STAGE},
    [DUNES]={"Дюны на фон","dunes wallpaper","Живые обои",STAGE},
    [BEACONS]={"Маяки на фон","beacons wallpaper","Живые обои",STAGE},
    [GARDEN]={"Звёздный сад на фон","garden wallpaper","Цветы в такт музыке",STAGE},
    [KOI]={"Пруд кои на фон","koi wallpaper","Волны в такт музыке",STAGE},
    [POSTCARD]={"Открытка «Домой»","gift haven postcard подарок","Рисунок с музыкой    ·    90 BPM",FILES},
};
static const char *aliases[APP_COUNT]={
    [TERM]="terminal",[FILES]="files home",[NOTES]="notes editor",[MUSIC]="music",
    [MONITOR]="monitor",[LIBRARY]="studio nex",[ECHO]="echo",[SETTINGS]="settings",
    [VAULT]="snapshots",[STAGE]="stage"
};
enum {X=(WIDTH-QUICK_W)/2,Y=119,ROWS=6,TOP=96,STEP=55};
static struct {
    bool active;
    TextField field;
    Hit items[APP_COUNT+FILE_COUNT+COUNT(actions)+16];
    File files[FILE_COUNT];
    bool programs[FILE_COUNT];
    int count,index,first;
} list;
static bool math(void) {return list.field.text[0]=='=';}
static int height(void) {
    return math()?RESULT_H:TOP+STEP*clamp(list.count,2,ROWS)+50;
}
bool quick_active(void) {return list.active;}
static int lower(int c) {
    if ((c>='A' && c<='Z') || (c>=0x410 && c<=0x42f)) return c+32;
    return c==0x401?0x451:c;
}
/* Stable order within each class: whole name, prefix, substring. */
static int match(const char *text) {
    for (const char *p=text;*p;codepoint(&p)) {
        const char *s=p,*q=list.field.text;
        while (*s && *q) {
            if (lower(codepoint(&q))!=lower(codepoint(&s))) break;
            if (!*q) return p!=text?2:*s?1:0;
        }
    }
    return 3;
}
static void add(enum KindOfHit kind,int id,const char *label,const char *alias,int initial) {
    int rank=initial;
    if (*list.field.text) {
        rank=min(match(label),match(alias));
        if (rank>2) return;
    }
    if ((unsigned)list.count==COUNT(list.items)) return;
    int i=list.count++;
    while (i && list.items[i-1].rank>rank) {list.items[i]=list.items[i-1];i--;}
    list.items[i]=(Hit){kind,id,rank};
}
static void search(void) {
    list.first=list.index=list.count=0;
    for (int i=0;i<APP_COUNT;i++) {
        int initial=i==MUSIC?0:i==FILES?3:i==LIBRARY?4:9;
        add(APP,i,app_name(i),aliases[i],initial);
    }
    for (int i=0;library_sample(i);i++) {
        const Sample *s=library_sample(i);
        add(SAMPLE,i,s->title,s->name,same(s->name,"beacons")?5:12);
    }
    for (unsigned i=0;i<COUNT(actions);i++)
        add(ACTION,i,actions[i].name,actions[i].alias,i==PULSE?1:i==CALCULATE?2:10);
    for (int i=0;i<FILE_COUNT;i++) {
        const File *f=fs_info(i);
        if (!f) continue;
        list.files[i]=*f;
        list.programs[i]=notes_executable(i);
        add(HOME,i,f->name,"",14);
    }
}
void quick_open(bool calculate,bool from_notes) {
    stage_blur();
    list.active=true;
    field_set(&list.field,"");
    evaluate_begin(calculate?&list.field:NULL,from_notes);
    if (!calculate) search();
    repaint();
}
void quick_close(void) {
    if (!list.active) return;
    list.active=false;
    evaluate_cancel();
    repaint();
}
void quick_tick(void) {
    if (list.active && math()) evaluate_tick(&list.field);
}
static void action(int id) {
    switch (id) {
    case PULSE:ambient_start("pulse");break;
    case BIRDS:ambient_start("flock");break;
    case DUNES:ambient_start("dunes");break;
    case BEACONS:ambient_start("beacons");break;
    case GARDEN:ambient_start("garden");break;
    case KOI:ambient_start("koi");break;
    case DAWN:background(0);break;
    case AURORA:background(1);break;
    case NEXT:music_skip(1);return;
    case PLAY_ALL:music_command("music","album");return;
    case CALCULATE:quick_open(true,false);return;
    case POSTCARD:card_open(CARD_HOME);return;
    }
    show_desktop();
}
static void activate(Hit h,bool other) {
    int id=h.id;
    if (h.kind==HOME) {
        const File *now=fs_info(id),*seen=list.files+id;
        if (!now || !same(now->name,seen->name) || now->revision!=seen->revision ||
            now->sum!=seen->sum || now->size!=seen->size || notes_executable(id)!=list.programs[id]) {
            search();
            popup("Файл изменился. Выбери его снова");
            return;
        }
        quick_close();
        if (list.programs[id]) {
            if (other) notes_load(id);
            else files_reveal(id);
        } else if (other || !music_file(now->name)) notes_load(id);
        return;
    }
    quick_close();
    if (h.kind==APP) open_app(id);
    if (h.kind==ACTION) action(id);
    if (h.kind==SAMPLE) {
        const Sample *s=library_sample(id);
        if (other) library_edit(s->name);
        else {
            int track=track_id(s->name);
            if (track>=0) music_key('1'+track);
            else if (same(s->name,"harp")) library_harp();
            else library_launch(s);
        }
    }
}
static void move(int delta) {
    if (!list.count) return;
    list.index=clamp(list.index+delta,0,list.count-1);
    list.first=clamp(list.first,max(0,list.index-ROWS+1),list.index);
}
void quick_key(int code) {
    if (code==27) {quick_close();return;}
    bool ctrl=input.modifiers&CTRL;
    if (ctrl && code==' ') {input.ru=!input.ru;repaint();return;}
    if (math() && evaluate_key(&list.field,code)) return;
    if (!math() && code==13) {
        if (list.count) activate(list.items[list.index],ctrl);
        return;
    }
    if (code==KEY_UP || code==KEY_DOWN || code==KEY_PGUP || code==KEY_PGDN || code==9) {
        if (!math()) move(code==KEY_UP?-1:code==KEY_PGUP?-ROWS:code==KEY_PGDN?ROWS:
                          code==9 && (input.modifiers&SHIFT)?-1:1);
    } else {
        TextField old=list.field;
        field_edit(&list.field,code,QUERY_COLS,math());
        if (!same(old.text,list.field.text)) {
            if (math()) evaluate_schedule();
            else {evaluate_begin(NULL,false);search();}
        }
    }
    repaint();
}
static int row_at(int x,int y) {
    if (math() || x<16 || x>=QUICK_W-16 || y<TOP || y>=TOP+STEP*ROWS) return -1;
    int index=list.first+(y-TOP)/STEP;
    return index<list.count?index:-1;
}
void quick_hover(int x,int y) {
    int index=row_at(x-X,y-Y);
    if (index>=0 && list.index!=index) {list.index=index;repaint();}
}
void quick_click(int x,int y) {
    x-=X;y-=Y;
    if (!inside((Rect){0,0,QUICK_W,height()},x,y) ||
        inside((Rect){562,14,58,42},x,y)) {quick_close();return;}
    if (inside((Rect){56,18,494,34},x,y)) field_click(&list.field,x-56);
    else if (math()) evaluate_click(&list.field,x,y);
    else {
        int index=row_at(x,y);
        if (index>=0) activate(list.items[index],input.modifiers&CTRL);
    }
    repaint();
}
static void draw_item(Hit h,int y,bool active) {
    char detail[112],key[20];
    const char *name,*hint,*right;
    int id=h.id,image;
    Color accent=MUTED;
    switch (h.kind) {
    case APP:
        name=app_name(id);
        hint=visible(id)?"Открыто":"Приложение";
        if (id==STAGE) right="Ctrl+F12";
        else {
            fmt(key,sizeof(key),"F%u",id==LIBRARY?12u:(unsigned)id+1);
            right=key;
        }
        image=id;
        break;
    case SAMPLE: {
        const Sample *s=library_sample(id);
        int track=track_id(s->name);
        name=s->title;
        fmt(detail,sizeof(detail),"%s.nex    ·    %s",s->name,s->summary);
        hint=detail;
        right=track>=0?"Выбрать трек":s->kind;
        image=track>=0?MUSIC:ambient_valid(s->name)?STAGE:LIBRARY;
        accent=s->color;
        break;
    }
    case HOME: {
        const File *f=list.files+id;
        bool run=list.programs[id],score=track_extension(f->name);
        name=f->name;
        fmt(detail,sizeof(detail),"Home    ·    %u Б%s",f->size,run?"    ·    ELF":"");
        hint=detail;
        bool card=card_extension(f->name),art=art_extension(f->name);
        right=card?"Открытка":art?"Витраж":run?"Показать в F2":score?"В музыку":"В блокнот";
        image=card || run?FILES:art?STAGE:score?MUSIC:NOTES;
        accent=run?AMBER:BLUE;
        break;
    }
    default:
        name=actions[id].name;
        hint=actions[id].hint;
        image=actions[id].icon;
        right=id==CALCULATE?"=":"Действие";
        accent=MINT;
        break;
    }
    if (active) roundbox(X+16,y,QUICK_W-32,STEP-2,10,0x263646);
    if (h.kind==ACTION && id==CALCULATE) {
        roundbox(X+25,y+3,46,46,12,0x554886);
        center(X+48,y+6,BODY,INK,"+   -");
        center(X+48,y+25,BODY,INK,"×   ÷");
    } else if (h.kind==ACTION && (id==PULSE || id==BIRDS || id==DUNES || id==BEACONS || id==GARDEN || id==KOI)) {
        int left=X+25;
        roundbox(left,y+3,46,46,12,0x263954);
        circle(left+23,y+24,12,AMBER);
        for (int j=0;j<7;j++) {
            int depth=6+(j*13%21);
            roundbox(left+6+5*j,y+39-depth,4,depth,2,0x0b2637);
            roundbox(left+7+5*j,y+41-depth,2,depth-2,1,MINT);
        }
    } else icon(image,X+25,y+3);
    text(X+85,y+5,BODY,INK,name);
    text(X+85,y+28,SMALL,active?0xd4e2f5:MUTED,hint);
    text(X+QUICK_W-33-text_width(SMALL,right),y+18,SMALL,active?AMBER:accent,right);
}
static const char *controls(void) {
    if (!list.count) return "Esc   Закрыть      =   Калькулятор";
    Hit h=list.items[list.index];
    if (h.kind==SAMPLE) return "Enter   Запустить      Ctrl+Enter   Открыть код      ↑ ↓   Выбор";
    if (h.kind==HOME && list.programs[h.id])
        return "Enter   Показать в папке      Ctrl+Enter   Запустить      ↑ ↓   Выбор";
    if (h.kind==HOME && track_extension(list.files[h.id].name))
        return "Enter   В музыку      Ctrl+Enter   Как текст      ↑ ↓   Выбор";
    return "Enter   Открыть      ↑ ↓   Выбор      PgDn   Дальше      =   Вычислить";
}
void quick_draw(void) {
    int h=height();
    for (int i=3;i>0;i--) shade(X-3*i,Y-i,QUICK_W+6*i,h+5*i,17+2*i,0x030611,56);
    roundbox(X,Y,QUICK_W,h,18,0x667488);
    roundbox(X+1,Y+1,QUICK_W-2,h-2,17,PANEL);
    circle(X+31,Y+33,9,AMBER);circle(X+31,Y+33,7,PANEL);
    line(X+37,Y+39,X+44,Y+46,AMBER);line(X+38,Y+39,X+45,Y+46,AMBER);
    field_draw(&list.field,X+56,Y+18,494,true);
    if (!list.field.text[0]) text(X+72,Y+25,BODY,MUTED,"Приложения, примеры, файлы или =выражение");
    roundbox(X+563,Y+19,54,32,8,EDGE);
    center(X+590,Y+26,SMALL,INK,"Esc");
    if (math()) {evaluate_draw(X,Y,&list.field);return;}
    char count[28];
    fmt(count,sizeof(count),"%u / %u",list.count?(unsigned)list.index+1:0,(unsigned)list.count);
    text(X+27,Y+67,SMALL,AMBER,*list.field.text?"Результаты":"Быстрый доступ");
    text(X+QUICK_W-32-text_width(SMALL,count),Y+67,SMALL,MUTED,count);
    for (int j=0;j<ROWS && list.first+j<list.count;j++)
        draw_item(list.items[list.first+j],Y+TOP+j*STEP,list.first+j==list.index);
    if (!list.count) {
        center(WIDTH/2,Y+117,TITLE,INK,"Ничего не найдено");
        center(WIDTH/2,Y+151,BODY,MUTED,"Проверь раскладку или введи часть имени");
    }
    box(X+23,Y+h-44,QUICK_W-46,1,EDGE);
    text(X+27,Y+h-32,SMALL,MUTED,controls());
}
