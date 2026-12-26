#include "workshop.h"
#include "filter.h"
#include "histogram.h"
#include "editor.h"

static const struct {const char *id,*title;Color color;} tools[]={
    {"stats","Объём текста",MINT},
    {"tidy","Концы строк",BLUE},
    {"caps","Заглавные буквы",AMBER},
    {"calc","Калькулятор",0xc7a3ff},
    {"histogram","Частоты байтов",0x6ad9e3},
};
enum {
    CUSTOM=COUNT(tools),COLS=36,ROWS=11,TOP=68,STEP=36,CUSTOM_TOP=TOP+STEP*CUSTOM,
    VIEW_X=354,PLOT_X=45,PLOT_Y=158,PLOT_HEIGHT=112,BYTES_PER_ROW=8
};
typedef struct {char data[FILE_SIZE+1];unsigned len;} Bytes;
static struct {
    File input,source;
    int tool,page;
    unsigned arg,selected;
    Histogram summary;
    Bytes before,after;
    bool ready,output,failed,hex;
} state;
static bool histogram_tool(void) {
    return state.tool<CUSTOM && same(tools[state.tool].id,"histogram");
}
static bool graph(void) {
    return state.output && !state.hex && histogram_tool() && state.after.len==HISTOGRAM_BYTES;
}
static void receive(const uint8_t *bytes,unsigned n) {
    state.page=0;
    state.failed=!bytes;
    state.ready=state.output=!state.failed;
    if (bytes) {
        memcpy(state.after.data,bytes,n);
        state.after.data[n]=0;
        state.after.len=n;
        if (histogram_tool() && n==HISTOGRAM_BYTES) {
            state.summary=histogram_summary(state.after.data);
            state.selected=state.summary.peak;
        }
    }
    repaint_app(LIBRARY);
}
static FilterPreview preview={.receive=receive};
static void reset(void) {
    if (preview.pid) kill_task(preview.pid);
    state.page=0;
    state.ready=state.output=state.failed=state.hex=false;
}
static bool extension(const File *file,const char *suffix) {
    unsigned n=strlen(file->name);
    return n>4 && same(file->name+n-4,suffix);
}
/* Preserve a snapshot of what was actually displayed. Before executing a
 * local source, check its identity again. A redraw alone never runs code. */
static void adopt(bool source,int index) {
    reset();
    const File *file=fs_info(index);
    File *item=source?&state.source:&state.input;
    *item=file?*file:(File){0};
    if (source) return;
    if (item->size) memcpy(state.before.data,fs_data(index),item->size);
    state.before.data[item->size]=0;
    state.before.len=item->size;
}
static void select_file(bool source,int direction) {
    int index=fs_find(source?state.source.name:state.input.name);
    if (index<0 && direction<0) index=0;
    for (unsigned j=0;j<FILE_COUNT;j++) {
        index=(index+FILE_COUNT+direction)%FILE_COUNT;
        const File *file=fs_info(index);
        if (!file || (source && !extension(file,".nex"))) continue;
        adopt(source,index);
        return;
    }
    adopt(source,-1);
}
void workshop_select(int index,bool source) {
    adopt(source,index);
    if (source) state.tool=CUSTOM;
}
void workshop_open(void) {
    state.tool=0;
    state.arg=0;
    state.input=state.source=(File){0};
    select_file(true,1);
    select_file(false,1);
}
void workshop_close(void) {reset();}
static int check(const File *item) {
    int index=fs_find(item->name);
    const File *file=fs_info(index);
    if (!file || file->revision!=item->revision || file->sum!=item->sum) return -1;
    return index;
}
static void refresh(bool source) {
    int index=fs_find(source?state.source.name:state.input.name);
    if (index>=0) adopt(source,index);
    else select_file(source,1);
    popup(source?"Выбери программу .nex из Home":"Проверь файл в Home и повтори запуск");
}
static void run(void) {
    if (preview.pid) {reset();return;}
    int index=check(&state.input);
    if (index<0) {refresh(false);return;}
    bool custom=state.tool==CUSTOM;
    if (custom && check(&state.source)<0) {refresh(true);return;}
    reset();
    const char *program=custom?state.source.name:tools[state.tool].id;
    const char *error=filter_preview(&preview,program,index,custom?state.arg:0);
    if (error) popup("Не удалось запустить фильтр");
}
static const char *save(const char *name) {
    if (!state.ready) return "Сначала запусти фильтр";
    if (fs_find(name)>=0) return "Такой файл уже есть";
    const char *err=fs_write(name,state.after.data,state.after.len);
    if (err) return err;
    popup(fs_mode()==FS_DISK?"Результат сохранён":"Результат в памяти до перезапуска");
    return NULL;
}
static void save_as(void) {
    if (!state.ready) {popup("Запусти фильтр клавишей Enter");return;}
    char name[FILE_NAME];
    const char *stem=state.tool==CUSTOM?"result":tools[state.tool].id;
    unsigned i=0;
    const char *suffix=histogram_tool()?"bin":"txt";
    do {fmt(name,sizeof(name),"%s%u.%s",stem,++i,suffix);} while (fs_find(name)>=0);
    filename_begin(LIBRARY,"Сохранить результат",name,save);
}
static void choose(int id) {
    id=clamp(id,0,CUSTOM);
    if (id!=state.tool) {
        reset();
        state.tool=id;
    }
}
void workshop_key(int code) {
    switch (code) {
        case KEY_UP: choose(state.tool-1);break;
        case KEY_DOWN: choose(state.tool+1);break;
        case KEY_HOME: choose(0);break;
        case KEY_END: choose(CUSTOM);break;
        case KEY_LEFT: case KEY_RIGHT: select_file(false,code==KEY_LEFT?-1:1);break;
        case '[': case ']': choose(CUSTOM);select_file(true,code=='['?-1:1);break;
        case KEY_PGUP:
            if (graph()) {if (state.selected) state.selected--;}
            else state.page=max(0,state.page-1);
            break;
        case KEY_PGDN:
            if (graph()) {if (state.selected<BIN_COUNT-1) state.selected++;}
            else if (state.page<FILE_SIZE) state.page++;
            break;
        case 'h': state.hex=!state.hex;state.page=0;break;
        case 13: run();break;
        case 32:
            if (state.ready) {state.output=!state.output;state.page=0;}
            break;
        case 'e':
            if (state.tool!=CUSTOM) library_edit(tools[state.tool].id);
            else {
                int index=check(&state.source);
                if (index<0) refresh(true);
                else notes_load(index);
            }
            break;
        case 's': save_as();break;
        default:
            if (state.tool==CUSTOM && (code==8 || (code>='0' && code<='9'))) {
                uint64_t n=code==8?state.arg/10:(uint64_t)state.arg*10+code-'0';
                if (n>UINT32_MAX) {popup("Максимум 4294967295");return;}
                reset();
                state.arg=n;
            }
    }
}
void workshop_click(int x,int y) {
    if (x>=18 && x<316) {
        if (y>=TOP && y<CUSTOM_TOP) choose((y-TOP)/STEP);
        if (y>=CUSTOM_TOP && y<CUSTOM_TOP+59) {
            choose(CUSTOM);
            if (y>=CUSTOM_TOP+22 && x<63) workshop_key('[');
            if (y>=CUSTOM_TOP+22 && x>=272) workshop_key(']');
        }
        if (y>=331 && y<363) {
            if (x<63) workshop_key(KEY_LEFT);
            if (x>=272) workshop_key(KEY_RIGHT);
        }
        if (y>=394 && y<426) workshop_key(x<146?'e':13);
    }
    if (x>=VIEW_X && x<VIEW_X+346) {
        if (x>=VIEW_X+166 && x<VIEW_X+250 && y>=61 && y<93) workshop_key('h');
        int bin=x-VIEW_X-PLOT_X;
        if (graph() && bin>=0 && bin<BIN_COUNT && y>=PLOT_Y && y<PLOT_Y+PLOT_HEIGHT)
            state.selected=bin;
        if (y>=345 && y<377) {
            if (x<400) workshop_key(KEY_PGUP);
            if (x>=654) workshop_key(KEY_PGDN);
        }
        if (y>=394 && y<426 && state.ready) workshop_key(x<518?32:'s');
    }
}
/* One screen row holds 36 code points. A zero in a binary file is data,
 * not a terminator. CRLF takes one line and the last byte may be UTF-8. */
static unsigned row(const Bytes *b,unsigned start,char *line) {
    if (state.hex) {
        static const char digits[]="0123456789ABCDEF";
        fmt(line,COLS+1,"%04x ",start);
        unsigned at=5;
        for (unsigned j=0;j<BYTES_PER_ROW && start<b->len;j++) {
            unsigned byte=(uint8_t)b->data[start++];
            line[at++]=' ';
            line[at++]=digits[byte>>4];
            line[at++]=digits[byte&15];
        }
        line[at]=0;
        return start;
    }
    const char *p=b->data+start,*end=b->data+b->len;
    unsigned n=0;
    for (unsigned col=0;col<COLS && p<end && *p!='\n' && *p!='\r';col++) {
        const char *first=p;
        int c=codepoint(&p);
        if (c<32 || c==127) line[n++]=c=='\t'?' ':'.';
        else while (first<p) line[n++]=*first++;
    }
    if (p<end && *p=='\r') p++;
    if (p<end && *p=='\n') p++;
    line[n]=0;
    return p-b->data;
}
static void plot(int x,int y) {
    char line[80];
    Histogram h=state.summary;
    unsigned k=state.selected;
    unsigned value=bin_count(state.after.data,k);
    char glyph[]={k>=33 && k<127?(char)k:0,0};
    fmt(line,sizeof(line),"0x%02x   %s",k,glyph);
    text(x+20,y+116,MONO,AMBER,line);
    fmt(line,sizeof(line),"Повторов   %u",value);
    text(x+325-text_width(BODY,line),y+116,BODY,INK,line);

    int left=x+PLOT_X,base=y+PLOT_Y+PLOT_HEIGHT;
    for (int j=0;j<=4;j++) box(left,base-j*PLOT_HEIGHT/4,BIN_COUNT,1,0x243045);
    box(left+k,base-PLOT_HEIGHT,1,PLOT_HEIGHT,0x654730);
    for (unsigned i=0;i<BIN_COUNT;i++) {
        unsigned n=bin_count(state.after.data,i);
        if (!n) continue;
        int height=(n*PLOT_HEIGHT+h.count-1)/h.count;
        Color color=i==k?AMBER:i>=32 && i<127?MINT:BLUE;
        box(left+i,base-height,1,height,color);
    }
    box(left+k-2,base,5,3,AMBER);
    for (unsigned i=0;i<=4;i++) {
        unsigned n=i<4?i*64:255;
        fmt(line,sizeof(line),"%02x",n);
        center(left+n,base+6,SMALL,MUTED,line);
    }
    fmt(line,sizeof(line),"Разных   %u      Максимум   %u",h.distinct,h.count);
    center(x+173,y+305,SMALL,MUTED,line);
}
static void display(int x,int y) {
    const Bytes *b=state.output?&state.after:&state.before;
    char line[4*COLS+1];
    unsigned at=0,start=0;
    int total=0;
    if (graph()) total=1;
    else if (state.hex) {
        unsigned span=BYTES_PER_ROW*ROWS;
        total=b->len?1+(b->len-1)/span:1;
        start=span*min(state.page,total-1);
    } else {
        do {
            if (total<=state.page) start=at;
            for (int j=0;j<ROWS && at<b->len;j++) at=row(b,at,line);
            total++;
        } while (at<b->len);
    }
    state.page=min(state.page,total-1);
    Color color=state.output?MINT:BLUE;
    text(x,y+68,BODY,color,state.output?"Результат":"Исходный файл");
    button(x+166,y+61,84,"HEX  H",state.hex);
    fmt(line,sizeof(line),"%u Б",b->len);
    text(x+346-text_width(BODY,line),y+68,BODY,MUTED,line);
    roundbox(x-5,y+99,356,236,9,BLACK);
    if (graph()) plot(x,y);
    else for (int j=0;j<ROWS && start<b->len;j++) {
        start=row(b,start,line);
        text(x+10,y+107+20*j,MONO,INK,line);
    }
    if (!b->len) center(x+173,y+204,BODY,MUTED,state.input.name[0]?"Пустой файл":"В Home нет файлов");
    button(x,y+345,46,"↑",false);
    button(x+300,y+345,46,"↓",false);
    if (preview.pid) fmt(line,sizeof(line),"Обработка   /   PID %u",preview.pid);
    else if (state.failed) copystr(line,sizeof(line),"Нет результата. См. F1");
    else if (graph()) fmt(line,sizeof(line),"Байт   %u / 255",state.selected);
    else fmt(line,sizeof(line),"Страница %u / %u",state.page+1,total);
    center(x+173,y+353,SMALL,state.failed?RED:MUTED,line);
    if (state.ready) {
        button(x,y+394,156,state.output?"К исходнику":"К результату",false);
        button(x+166,y+394,180,"Сохранить как",true);
    } else center(x+173,y+401,SMALL,MUTED,"До сохранения диск не изменится");
}
static void selector(int x,int y,const char *name) {
    button(x+24,y,38,"←",false);
    button(x+272,y,38,"→",false);
    center(x+167,y+6,MONO,*name?INK:MUTED,*name?name:"—");
}
void workshop_draw(int x,int y,int h) {
    char buf[128];
    for (int i=0;i<CUSTOM;i++) {
        int py=y+TOP+i*STEP;
        bool active=state.tool==i;
        if (active) roundbox(x+18,py,298,STEP-3,9,0x263445);
        roundbox(x+32,py+7,4,19,2,tools[i].color);
        text(x+49,py+7,BODY,active?INK:MUTED,tools[i].title);
        fmt(buf,sizeof(buf),"%s.nex",tools[i].id);
        text(x+303-text_width(SMALL,buf),py+9,SMALL,MUTED,buf);
    }
    bool custom=state.tool==CUSTOM;
    if (custom) roundbox(x+18,y+CUSTOM_TOP,298,59,9,0x263445);
    fmt(buf,sizeof(buf),"Своя .nex     [  ]       n = %u",state.arg);
    text(x+29,y+CUSTOM_TOP+3,SMALL,custom?MINT:MUTED,buf);
    selector(x,y+CUSTOM_TOP+22,state.source.name);
    text(x+29,y+310,SMALL,MUTED,"Документ из Home");
    selector(x,y+331,state.input.name);
    if (custom) text(x+29,y+368,SMALL,MUTED,"Число   0–9        Стереть   Backspace");
    if (!custom && same(tools[state.tool].id,"calc"))
        text(x+29,y+368,SMALL,MUTED,"Целые числа   ( )   +   -   *   /   %");
    button(x+24,y+394,114,"Код  E",false);
    button(x+146,y+394,164,preview.pid?"Стоп":"Пуск  Enter",!state.ready);
    box(x+333,y+73,1,h-134,EDGE);
    display(x+VIEW_X,y);
    text(x+26,y+h-30,SMALL,MUTED,"↑ ↓   Фильтр     ← →   Файл     PgUp / PgDn   Листать     H   HEX     Пробел   Сравнить     S   Записать");
}
