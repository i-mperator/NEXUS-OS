#include "stage.h"
#include "sketch.h"
#include "ambient.h"
#include "music.h"
#include "ui.h"
#include "offer.h"
#include "editor.h"
#include "art.h"
#include "palette.h"

enum { SURFACE_PAGES=(VIEW_BYTES+PAGE-1)/PAGE, LEFT=28,TOP=57,ZOOM=4 };
static Task *active;
/* Separate physical keys so releasing A does not release the left arrow. */
static unsigned held;
void stage_blur(void) {
    held=0;
    offer_blur();
    if (active) {
        active->window.events=0;
        active->window.motion=0;
        active->window.can_chime=false;
    }
}
void stage_direction(int code,bool down) {
    if (!active || !focused(STAGE)) return;
    if (down && ((input.modifiers&(CTRL|ALT)) || filename_open(STAGE))) return;
    unsigned mask;
    switch (code) {
        case KEY_LEFT:mask=KEYBIT_LEFT;break;
        case KEY_RIGHT:mask=KEYBIT_RIGHT;break;
        case KEY_UP:mask=KEYBIT_UP;break;
        case KEY_DOWN:mask=KEYBIT_DOWN;break;
        case 'a':mask=KEYBIT_LEFT<<4;break;
        case 'd':mask=KEYBIT_RIGHT<<4;break;
        case 'w':mask=KEYBIT_UP<<4;break;
        case 's':mask=KEYBIT_DOWN<<4;break;
        default:return;
    }
    if (down) held|=mask;else held&=~mask;
}
/* The remaining 1 KiB of a four-page surface belongs to this canvas
 * alone. A color change becomes visible atomically with its frame. */
_Static_assert(VIEW_BYTES+256*sizeof(Color)==SURFACE_PAGES*PAGE,"surface layout");
static Color *lut(const Task *p) {return (Color *)(p->window.pixels+VIEW_BYTES);}
const uint32_t *stage_colors(const Task *p) {return lut(p);}
bool stage_inks(Task *p,uint64_t address) {
    uint32_t colors[INK_COUNT];
    if (!p->window.pixels || !user_copy(p,colors,address,sizeof(colors),false)) return false;
    for (unsigned i=0;i<INK_COUNT;i++) p->window.next_inks[i]=colors[i]&0xffffff;
    p->window.recolor=true;
    return true;
}
static Task *next(Task *p) {
    unsigned i=p-tasks;
    for (unsigned k=1;k<TASK_LIMIT;k++) {
        Task *other=tasks+(i+k)%TASK_LIMIT;
        if (other->window.pixels && !sketch_owns(other)) return other;
    }
    return NULL;
}
static void select(Task *task) {
    if (active!=task && filename_open(STAGE)) filename_cancel();
    stage_blur();
    active=task;
    if (active) logf("STAGE focus pid=%u\n",active->pid);
    repaint_app(STAGE);
}
/* Route quick key presses to the requested scene during its compilation.
 * The task slot holds input until the first present. If the user changes
 * focus meanwhile, opening the surface must not bring it back on top. */
bool stage_loading(void) {return active && !active->window.pixels;}
void stage_expect(int compiler) {
    Task *p=task_lookup(compiler);
    if (!p || !p->build || !desktop_ready()) return;
    select(p);
    open_app(STAGE);
}
void stage_handoff(Task *compiler,Task *child) {
    // The slot already holds the program. The old PID exists in a private copy.
    if (active!=child) return;
    child->window.events=compiler->window.events;
    child->window.motion=compiler->window.motion;
    logf("STAGE focus pid=%u\n",child->pid);
}
void stage_show(Task *task) {
    if (!task || !task->window.pixels) return;
    if (sketch_owns(task)) {open_app(NOTES);return;}
    select(task);
    open_app(STAGE);
}
bool stage_attach(Task *p) {
    if (!desktop_ready() || p->window.pixels || !offer_restore(p)) return false;
    p->window.pixels=pages(SURFACE_PAGES);
    if (!p->window.pixels) return false;
    p->frames+=SURFACE_PAGES;
    p->window.instrument=p->frame.rdx==WINDOW_INSTRUMENT;
    for (unsigned i=0;i<256;i++)
        lut(p)[i]=(palette[i*3]<<16)|(palette[i*3+1]<<8)|palette[i*3+2];
    if (sketch_owns(p)) return true;
    if (active==p) {repaint_app(STAGE);return true;}
    if (!ambient_attach(p)) stage_show(p);
    else if (!active) select(p);
    return true;
}
void stage_detach(Task *p) {
    if (active==p) select(next(p));
    if (!p->window.pixels) return;
    release(p->window.pixels,SURFACE_PAGES);
    p->window.pixels=NULL;
}
void stage_swap(Task *p,const uint8_t *pixels) {
    memcpy(p->window.pixels,pixels,VIEW_BYTES);
    if (p->window.recolor) {
        memcpy(lut(p),p->window.next_inks,sizeof(p->window.next_inks));
        p->window.recolor=false;
    }
    p->window.sequence++;
    if (p->window.sequence==1) logf("STAGE first pid=%u\n",p->pid);
    if (sketch_owns(p)) {sketch_present(p);return;}
    bool foreground=p==active && focused(STAGE);
    bool wallpaper=ambient_has(p) && !foreground;
    if (wallpaper) repaint();
    else if (p==active) repaint_app(STAGE);
    p->state=WAITING;
    p->wake=ticks+(wallpaper?(desktop_empty()?8:24):3);
}
bool stage_wake(Task *p) {
    if (p==active && filename_open(STAGE)) return false;
    if (sketch_owns(p)) {
        if (p->window.waiting ? !p->window.events : ticks<p->wake) return false;
        if (!sketch_wake(p)) return false;
        p->window.waiting=false;
        return true;
    }
    bool background=p!=active || !focused(STAGE);
    if (background && !ambient_has(p)) return false;
    unsigned directions=background?0:(held|(held>>4))&15;
    bool gesture=!background && p->window.events;
    // Compare against the input last delivered, even when focus changed
    // in the middle of drawing. A release can be an all-zero event.
    bool transition=background!=p->window.background;
    if (p->window.waiting) {
        if (!gesture && !transition && directions==p->window.directions) return false;
    } else if (ticks<p->wake && !transition && !(p->window.instrument && gesture)) return false;
    p->window.waiting=false;
    p->window.directions=directions;
    p->window.background=background;
    p->window.can_chime=!background;
    if (!background && p->window.instrument && playing && music_level()) audio_interactive();
    unsigned events=background?KEYBIT_BACKGROUND:stage_input(p);
    p->frame.rax=events|((uint64_t)directions<<32)|((uint64_t)music_lights()<<36);
    return true;
}
bool stage_chime(Task *p,uint64_t mask) {
    if (p!=active || !p->window.can_chime || !focused(STAGE) || mask>255 ||
        !synth_chime((unsigned)mask)) return false;
    p->window.can_chime=false;
    p->window.instrument=true;
    return true;
}
bool stage_phrase(Task *p,uint64_t address) {
    uint8_t steps[PHRASE_STEPS];
    if (p!=active || !p->window.pixels || !focused(STAGE) ||
        !user_copy(p,steps,address,sizeof(steps),false)) return false;
    unsigned notes=0;
    for (unsigned i=0;i<sizeof(steps);i++) notes|=steps[i];
    memcpy(p->window.phrase,steps,sizeof(steps));
    if (p->window.has_phrase!=!!notes) repaint_app(STAGE);
    p->window.has_phrase=notes!=0;
    return true;
}
void stage_status(void) {
    unsigned count=0;
    for (unsigned i=0;i<TASK_LIMIT;i++) {
        const Task *p=tasks+i;
        if (!p->window.pixels) continue;
        count++;
        print("canvas pid=%u frames=%u %s crc=%08x",p->pid,p->window.sequence,
              sketch_owns(p)?"preview":p!=active || !focused(STAGE)?ambient_has(p)?"background":"hidden":p->paused?"paused":"visible",
              crc32(p->window.pixels,VIEW_BYTES));
    }
    if (!count) console("no canvases");
}
void stage_close(void) {
    if (active && offer_stop(active)) kill_task(active->pid);
    if (!active) close_app(STAGE);
}
void stage_key(int code) {
    if (!active) {
        if (code==13 && spawn("flock",0)<0) popup("Нет места для новой задачи");
        if (code=='e') open_app(LIBRARY);
        return;
    }
    if (code>='A' && code<='Z') code+='a'-'A';
    if (stage_loading() && (code=='p' || code=='b' || code==9)) return;
    if (code=='m' && (input.modifiers&CTRL)) {
        card_compose(offer_art(active));
        return;
    }
    if ((input.modifiers&CTRL) && (code=='z' || code=='y' || code=='d')) {
        active->window.events|=code=='d'?KEYBIT_DUPLICATE:KEYBIT_UNDO;
        return;
    }
    if (code=='s' && (input.modifiers&CTRL)) {
        if (active->offer) offer_save(active,input.modifiers&SHIFT);
        else if (active->window.has_phrase) music_phrase(active->window.phrase);
        else popup("Сцена пока не передала ни одной ноты");
        return;
    }
    if (code>='1' && code<='8') {
        active->window.events=(active->window.events&~(7u<<NOTE_SHIFT))|
            KEYBIT_NOTE|((unsigned)(code-'1')<<NOTE_SHIFT);
        return;
    }
    switch (code) {
        case KEY_LEFT: case 'a': active->window.events|=KEYBIT_LEFT;break;
        case KEY_RIGHT: case 'd': active->window.events|=KEYBIT_RIGHT;break;
        case KEY_UP: case 'w': active->window.events|=KEYBIT_UP;break;
        case KEY_DOWN: case 's': active->window.events|=KEYBIT_DOWN;break;
        case 32: active->window.events|=KEYBIT_ACTION;break;
        case 13: active->window.events|=KEYBIT_ENTER;break;
        case 'r': active->window.events|=KEYBIT_RESET;break;
        case 9: {
            Task *other=next(active);
            if (other) select(other);
            break;
        }
        case 'p': task_pause(active->pid,!active->paused);break;
        case 'b': ambient_pin(active);break;
        case 'q': if (offer_stop(active)) kill_task(active->pid);break;
    }
}
void stage_pointer(Task *p,unsigned x,unsigned y,bool press) {
    unsigned point=KEYBIT_MOUSE|(x<<8)|(y<<16);
    if (!press) {
        point|=KEYBIT_DRAG;
        // A fast stroke can start and move before the next present.
        // Keep its first point, then deliver the latest endpoint.
        if ((p->window.events&(KEYBIT_MOUSE|KEYBIT_DRAG))==KEYBIT_MOUSE) {
            p->window.motion=point;
            return;
        }
    }
    p->window.motion=0;
    p->window.events=(p->window.events&0x7f00007f)|point;
}
unsigned stage_input(Task *p) {
    unsigned events=p->window.events;
    p->window.events=p->window.motion;
    p->window.motion=0;
    return events;
}
static void pointer(int x,int y,bool press) {
    if (!active || filename_open(STAGE) || !inside((Rect){LEFT,TOP,VIEW_W*ZOOM,VIEW_H*ZOOM},x,y)) return;
    stage_pointer(active,(x-LEFT)/ZOOM,(y-TOP)/ZOOM,press);
}
void stage_drag(int x,int y) {pointer(x,y,false);}
static bool art_editor(void) {
    return active && (art_builtin(active) || same(active->name,"glass.nex") || same(active->name,"glass.elf"));
}
void stage_hover(int x,int y,int oldx,int oldy) {
    if (art_editor() && art_help((x-LEFT)/ZOOM,(y-TOP)/ZOOM)!=art_help((oldx-LEFT)/ZOOM,(oldy-TOP)/ZOOM))
        repaint_app(STAGE);
}
void stage_click(int x,int y) {
    if (stage_loading()) return;
    if (!active) {
        if (inside((Rect){186,268,158,32},x,y)) stage_key(13);
        if (inside((Rect){354,268,158,32},x,y)) stage_key('e');
        return;
    }
    if (offer_art(active) && inside((Rect){491,447,180,34},x,y)) {
        card_compose(offer_art(active));
    } else if (y>=11 && y<43) {
        if (x>=108 && x<212 && active->offer) offer_save(active,input.modifiers&SHIFT);
        else if (x>=128 && x<212 && active->window.has_phrase) music_phrase(active->window.phrase);
        if (x>=220 && x<314) stage_key('b');
        if (x>=324 && x<430) stage_key(9);
        if (x>=440 && x<552) stage_key('p');
        if (x>=562 && x<668) stage_key('q');
    } else pointer(x,y,true);
}
void stage_draw(int x,int y,int w,int h) {
    if (stage_loading()) {
        center(x+w/2,y+190,TITLE,INK,"Сборка NEX");
        center(x+w/2,y+232,BODY,MUTED,"Q   Отменить");
        return;
    }
    if (!active) {
        center(x+w/2,y+165,TITLE,INK,"Сцена");
        center(x+w/2,y+208,BODY,MUTED,"Запусти стаю или создай свою программу на NEX");
        button(x+186,y+268,158,"Стая",true);
        button(x+354,y+268,158,"Студия",false);
        center(x+w/2,y+333,SMALL,MUTED,"Enter   Стая         E   Студия");
        return;
    }
    char line[80];
    bool harp=same(active->name,"harp.nex") || same(active->name,"harp.elf");
    bool art=art_editor();
    fmt(line,sizeof(line),"#%u  %s",active->pid,active->name);
    if (harp) fmt(line,sizeof(line),"#%u  Арфа",active->pid);
    if (active->offer) {
        const char *mark=offer_dirty(active)?" *":"";
        if (art) fmt(line,sizeof(line),"Витраж%s",mark);
        else fmt(line,sizeof(line),"#%u%s",active->pid,mark);
        button(x+108,y+11,104,"Сохранить",true);
    } else if (active->window.has_phrase) {
        if (!harp || text_width(MONO,line)>94) fmt(line,sizeof(line),"#%u",active->pid);
        button(x+128,y+11,84,"В F8",true);
    } else if (text_width(MONO,line)>184) fmt(line,sizeof(line),"#%u  Сцена",active->pid);
    text(x+LEFT,y+17,MONO,INK,line);
    button(x+220,y+11,94,ambient_has(active)?"Снять":"На фон",ambient_has(active));
    button(x+324,y+11,106,"Далее",false);
    button(x+440,y+11,112,active->paused?"Продолжить":"Пауза",active->paused);
    button(x+562,y+11,106,"Стоп",false);
    const Color *colors=stage_colors(active);
    for (unsigned j=0;j<VIEW_H;j++) {
        Color *row=surface+(y+TOP+j*ZOOM)*WIDTH+x+LEFT;
        for (unsigned i=0;i<VIEW_W;i++) {
            Color c=colors[active->window.pixels[j*VIEW_W+i]];
            for (int k=0;k<ZOOM;k++) row[i*ZOOM+k]=c;
        }
        for (int k=1;k<ZOOM;k++) memcpy(row+k*WIDTH,row,VIEW_W*ZOOM*sizeof(Color));
    }
    const char *help=art
        ?art_help((input.x-x-LEFT)/ZOOM,(input.y-y-TOP)/ZOOM)
        :harp
        ?"1–8   Струны      Enter   Аккорды      Пробел   Запись      R   Стереть"
        :same(active->name,"flock")
        ?"Мышь   Цель      Пробел   Вспугнуть      Enter   Полёт      R   Сначала"
        :same(active->name,"dunes.nex") || same(active->name,"dunes.elf")
        ?"Мышь   Кисть      Пробел   Поток      Enter   Материал      R   Сначала"
        :same(active->name,"beacons.nex") || same(active->name,"beacons.elf")
        ?"Стрелки   Курс      Пробел   Карта      Enter   Автопилот      R   Сначала"
        :same(active->name,"garden.nex") || same(active->name,"garden.elf")
        ?"Мышь   Росток     1–8   Свет     ↑ ↓   Рост     Пробел   Небо     R   Сброс     B   Фон"
        :same(active->name,"koi.nex") || same(active->name,"koi.elf")
        ?"Мышь   Волна    1–8   Капли    Пробел   Свет    Enter   Дождь    R   Сброс    B   Фон"
        :same(active->name,"relay.nex") || same(active->name,"relay.elf")
        ?"Стрелки   Курсор    Пробел   Ход    Enter   Подсказка    Ctrl+Z   Отмена    R   Сброс"
        :same(active->name,"pulse.nex") || same(active->name,"pulse.elf")
        ?"Пробел   Сияние      B   На фон      F9   Музыка      R   Сначала"
        :"Tab   Далее    P   Пауза    R   Сначала    Q   Стоп";
    text(x+LEFT,y+h-28,SMALL,MUTED,help);
    const char *path=offer_name(active);
    if (offer_art(active) && *path) fmt(line,sizeof(line),"%s    ·    Ctrl+M   Открытка",path);
    else if (offer_art(active)) copystr(line,sizeof(line),"Ctrl+M   Открытка");
    else if (*path) copystr(line,sizeof(line),path);
    else fmt(line,sizeof(line),"Кадр %u",active->window.sequence);
    text(x+w-LEFT-text_width(SMALL,line),y+h-28,SMALL,MINT,line);
}
