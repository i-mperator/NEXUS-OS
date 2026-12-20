#include "stage.h"
#include "card.h"
#include "clock.h"
#include "quick.h"
#include "sketch.h"
#include "ambient.h"
#include "document.h"
#include "rom.h"
#include "sky.h"
#include "settings.h"
#include "music.h"
#include "ui.h"
#include "fs.h"
#include "task.h"

enum { BAR=36,DOCK_Y=676,SPACE=90,DOCK_X=(WIDTH-SPACE*APP_COUNT)/2 };
typedef struct {const char *name;Rect r;bool shown;} Window;
static Window windows[APP_COUNT]={
    [TERM]={"Терминал",{92,115,760,480},false},
    [FILES]={"Файлы",{190,109,608,474},false},
    [NOTES]={"Блокнот",{260,148,676,500},false},
    [MONITOR]={"Монитор",{126,76,772,566},false},
    [ECHO]={"Эхо",{160,100,704,538},false},
    [STAGE]={"Сцена",{159,80,700,535},false},
    [LIBRARY]={"Студия",{150,87,724,520},false},
    [MUSIC]={"Музыка",{139,62,746,590},false},
    [VAULT]={"Снимки",{172,100,680,504},false},
    [SETTINGS]={"Настройки",{280,92,464,520},false},
};
static int z[APP_COUNT],count,drag=-1,dx,dy,hover=-1;
static bool dirty,menu,client_dirty,sketch_dirty;
static Color *wall;
static char stamp[8],date[48],toast[110];
static uint64_t deadline;
static unsigned theme;
const char *app_name(int app) {return windows[app].name;}
static int front(void) {return count?z[count-1]:-1;}
bool focused(int id) {return front()==id && !menu && !quick_active();}
bool desktop_ready(void) {return wall!=NULL;}
bool desktop_empty(void) {return !count && !menu && !quick_active();}
void repaint(void) {dirty=true;}
void repaint_app(int id) {
    if (!visible(id)) return;
    if (!focused(id) || deadline) repaint();
    else client_dirty=true;
}
void repaint_sketch(void) {
    if (focused(NOTES) && !deadline && !filename_open(NOTES)) sketch_dirty=true;
    else repaint_app(NOTES);
}
void popup(const char *msg) {
    copystr(toast,sizeof(toast),msg);
    deadline=ticks+230;
    repaint();
}
void background(unsigned mode) {
    if (!wall) return;
    if (ambient_active()) ambient_reset();
    const Resource *r=rom_find(ROM_DATA,mode%2?"aurora.sky":"dawn.sky");
    uint8_t *data=rom_open(r);
    if (!data || !unpack_sky(data,r->size,wall,WIDTH*HEIGHT)) {
        if (data || !wall[0]) for (int i=0;i<WIDTH*HEIGHT;i++) wall[i]=0x132339;
        popup("Ошибка чтения фона");
        rom_drop(r,data);
        return;
    }
    rom_drop(r,data);
    theme=mode%2;
    repaint();
}
unsigned current_theme(void) {return theme;}
bool visible(int id) {return windows[id].shown;}
static void drop(int id) {
    for (int i=0;i<count;i++) if (z[i]==id) {
        count--;
        while (i<count) {z[i]=z[i+1];i++;}
        return;
    }
}
void open_app(int id) {
    if (id<0 || id>=APP_COUNT) return;
    if (front()==STAGE && id!=STAGE) stage_blur();
    if (front()!=id) {vault_cancel();filename_cancel();monitor_cancel();}
    drop(id);
    windows[id].shown=true;
    z[count++]=id;
    menu=false;
    repaint();
}
void desktop_expand_notes(bool expand) {
    static int left;
    Rect *r=&windows[NOTES].r;
    if (expand) left=r->x;
    r->w=NOTES_WIDTH+4+(expand?SKETCH_WIDTH:0);
    r->x=expand?(WIDTH-r->w)/2:left;
    repaint();
}
void close_app(int id) {
    if (id<0 || id>=APP_COUNT) return;
    if (id==STAGE) stage_blur();
    vault_cancel();
    if (filename_open(id)) filename_cancel();
    if (id==MONITOR) monitor_cancel();
    drop(id);
    windows[id].shown=false;
    if (id==LIBRARY) library_close();
    if (id==NOTES) sketch_close();
    if (drag==id) drag=-1;
    repaint();
}
void show_desktop(void) {
    quick_close();
    menu=false;
    while (count) close_app(front());
    repaint();
}
static int dock_id(int x,int y) {
    if (x<DOCK_X || y<DOCK_Y || y>=DOCK_Y+81 || x>=DOCK_X+SPACE*APP_COUNT) return -1;
    return (x-DOCK_X)/SPACE;
}
static void dock(void) {
    shade(DOCK_X-10,DOCK_Y+4,SPACE*APP_COUNT+20,82,21,0x030611,120);
    shade(DOCK_X-8,DOCK_Y,SPACE*APP_COUNT+16,82,19,0xa0b2d8,97);
    shade(DOCK_X-7,DOCK_Y+1,SPACE*APP_COUNT+14,80,18,0x0c1421,226);
    for (int i=0;i<APP_COUNT;i++) {
        int cx=DOCK_X+i*SPACE+SPACE/2;
        if (hover==i) shade(cx-42,DOCK_Y+4,84,74,14,INK,33);
        icon(i,cx-23,DOCK_Y+8);
        center(cx,DOCK_Y+57,SMALL,hover==i?AMBER:INK,windows[i].name);
        if (windows[i].shown) roundbox(cx-9,DOCK_Y+76,18,2,1,front()==i?AMBER:MUTED);
    }
}
/* Playback uses the DMA head, not the next buffer being composed. */
static const Rect media_bar={396,4,284,28};
static void meters(void) {
    Meter meter=music_meter();
    box(436,8,42,20,0x16202e);
    for (int i=0;i<8;i++) {
        int h=playing && preferences.meters ? 2+(meter.level[i]*15)/27 : 3;
        roundbox(438+5*i,18-h/2,3,h,1,playing?MINT:MUTED);
    }
}
static void player(void) {
    int x=media_bar.x;
    roundbox(x,4,284,28,14,0x16202e);
    circle(x+16,18,11,playing?AMBER:EDGE);
    if (playing) {
        box(x+12,13,3,10,BLACK);box(x+17,13,3,10,BLACK);
    } else for (int i=0;i<7;i++) box(x+14+i,13+i*5/7,1,11-2*(i*5/7),INK);
    meters();
    center(514,10,SMALL,INK,music_caption());
    box(550,10,1,16,EDGE);
    int level=music_level();
    roundbox(566,16,58,4,2,EDGE);
    if (level) roundbox(566,16,max(4,level*58/100),4,2,AMBER);
    circle(566+level*58/100,18,4,INK);
    char value[12];
    fmt(value,sizeof(value),"%u%%",(unsigned)level);
    center(651,10,SMALL,INK,value);
}
static void set_level(int x) {
    music_volume(((x-566)*100+29)/58);
    repaint();
}
static const Rect search_button={301,4,82,28};
static void search_toggle(bool calc) {
    if (quick_active()) {quick_close();return;}
    bool selection=focused(NOTES) && !filename_open(NOTES) && !find_visible();
    menu=false;
    drag=-1;
    quick_open(calc,selection);
}
static void bar(void) {
    shade(0,0,WIDTH,BAR,0,0x080c16,215);
    logo(17,10,AMBER);
    text(55,6,TITLE,INK,"NEXUS");
    if (menu) box(14,32,110,2,AMBER);
    box(139,10,1,16,EDGE);
    text(158,8,BODY,INK,count?windows[front()].name:"Рабочий стол");
    Color accent=quick_active()?AMBER:MUTED;
    roundbox(search_button.x,4,82,28,12,0x16202e);
    circle(316,17,6,accent);circle(316,17,4,0x16202e);
    line(320,21,325,26,accent);line(321,21,326,26,accent);
    text(334,10,SMALL,accent,"Ctrl K");
    if (audio_ready()) player();
    const char *disk=fs_mode()==FS_DISK?"HOME":fs_mode()==FS_RAM?"RAM":"READ ONLY";
    circle(720,18,4,fs_mode()==FS_READONLY?RED:MINT);
    text(731,10,SMALL,MUTED,disk);
    text(812,10,SMALL,INK,input.ru?"РУС":"ENG");
    box(862,10,1,16,EDGE);
    text(885,8,MONO,INK,stamp);
    int x=982;
    circle(x,18,8,MUTED);circle(x,18,6,0x0a101d);
    box(x-3,8,7,9,0x0a101d);box(x-1,8,2,10,MUTED);
}
static void menu_draw(void) {
    int height=16+35*(APP_COUNT+2);
    roundbox(10,42,236,height,14,EDGE);
    roundbox(11,43,234,height-2,13,PANEL);
    for (int i=0;i<APP_COUNT+2;i++) {
        int y=50+35*i;
        const char *name=i<APP_COUNT?windows[i].name:i==APP_COUNT?"Перезагрузка":"Выключить";
        if (inside((Rect){18,y,219,34},input.x,input.y)) roundbox(18,y,219,34,8,EDGE);
        text(30,y+7,BODY,i==APP_COUNT+1?RED:INK,name);
        if (i<APP_COUNT) {
            char s[6];fmt(s,sizeof(s),"F%u",i==LIBRARY?12u:(unsigned)i+1);
            if (i==STAGE) text(170,y+9,SMALL,MUTED,"Ctrl F12");
            else text(199,y+9,SMALL,MUTED,s);
        }
    }
}
/* Keep the widest merged interval of opaque pixels for each row above
 * each window. If two intervals don't meet we can safely redraw the
 * smaller one. Rounded corners and translucent shadows never occlude. */
static Span covered[APP_COUNT+1][HEIGHT];
static void cover_stack(void) {
    if (!count) return;
    memset(covered[count],0,sizeof(covered[0]));
    for (int i=count-1;i>=0;i--) {
        memcpy(covered[i],covered[i+1],sizeof(covered[0]));
        Rect r=windows[z[i]].r;
        for (int y=r.y;y<r.y+r.h;y++) {
            int margin=y<r.y+14 || y>=r.y+r.h-14?14:0;
            int l=r.x+margin,end=r.x+r.w-margin;
            Span *s=&covered[i][y];
            if (s->right>=l && s->left<=end) {
                s->left=min(s->left,l);
                s->right=max(s->right,end);
            } else if (s->right-s->left<end-l) *s=(Span){l,end};
        }
    }
}
static bool draw_wall(void) {
    if (ambient_draw()) return true;
    if (!count) {memcpy(surface,wall,SCREEN_BYTES);return false;}
    for (int y=0;y<HEIGHT;y++) {
        Span s=covered[0][y];
        unsigned begin=y*WIDTH;
        if (s.left) memcpy(surface+begin,wall+begin,s.left*sizeof(Color));
        if (s.right<WIDTH) memcpy(surface+begin+s.right,wall+begin+s.right,(WIDTH-s.right)*sizeof(Color));
    }
    return false;
}
static void draw_window(int id) {
    Window win=windows[id];
    Rect r=win.r;
    int x=r.x,y=r.y,w=r.w,h=r.h;
    // Only the perimeter survives the opaque window fill. Clip each band
    // independently to preserve the same corner coverage as the full shadow.
    const Rect bands[]={
        {x-8,y-4,w+16,18},{x-8,y+h-14,w+16,30},
        {x-8,y+14,8,h-28},{x+w,y+14,8,h-28}
    };
    for (unsigned j=0;j<COUNT(bands);j++) {
        if (!clip(bands[j])) continue;
        for (int i=4;i>0;i--)
            shade(x-2*i,y-i,w+4*i,h+4*i,15+i,0,24);
    }
    Color border=id==front()?0x546076:EDGE;
    for (int i=0;i<2;i++) if (clip((Rect){x,i?y+h-14:y,w,14}))
        roundbox(x,y,w,h,14,border);
    if (!clip(r)) {unclip();return;}
    box(x,y+14,1,h-28,border);
    box(x+w-1,y+14,1,h-28,border);
    roundbox(x+1,y+1,w-2,h-2,13,PANEL);
    roundbox(x+1,y+1,w-2,38,13,0x202935);
    box(x+1,y+18,w-2,22,0x202935);
    box(x+1,y+40,w-2,1,EDGE);
    circle(x+20,y+20,4,id==front()?AMBER:MUTED);
    text(x+34,y+10,BODY,INK,win.name);
    box(x+w-70,y+21,13,2,MUTED);
    for (int i=0;i<2;i++) {
        line(x+w-31+i,y+14,x+w-19+i,y+26,INK);
        line(x+w-31+i,y+26,x+w-19+i,y+14,INK);
    }
    if (clip((Rect){x+2,y+41,w-4,h-48})) app_draw(id,x+2,y+41,w-4,h-48);
    unclip();
}
static void render(void) {
    cover_stack();
    bool live=draw_wall();
    video_cover(count?covered[0]:NULL);
    if (!quick_active()) clock_draw(stamp,date,live);
    bar();
    /* A full stack of software-rendered windows can take longer than the
     * AC97 queue on TCG. Poll between windows without mixing in an ISR. */
    audio_service();
    for (int i=0;i<count;i++) {
        video_cover(i+1<count?covered[i+1]:NULL);
        draw_window(z[i]);
        audio_service();
    }
    dock();
    if (menu) menu_draw();
    if (quick_active()) quick_draw();
    if (deadline) {
        int w=text_width(BODY,toast)+34;
        roundbox(WIDTH/2-w/2,621,w,39,12,EDGE);
        roundbox(WIDTH/2-w/2+1,622,w-2,37,11,BLACK);
        center(WIDTH/2,631,BODY,INK,toast);
    }
}
static void pointer(int x,int y) {
    static const char *shape[]={
        "x","xx","xwx","xwwx","xwwwx","xwwwwx","xwwwwwx","xwwwwwwx",
        "xwwwwwwwx","xwwwwwwwwx","xwwwwwwwwwx","xwwwwwwwwwwx","xwwwwwwwwwwwx",
        "xwwwwwwxxxxxxx","xwwwxwwx","xwwxxwwwx","xwx xwwwx","xx   xwwwx",
        "x    xwwwx","      xwwwx","      xwwx","       xx"};
    Color save[22][14];
    int w=min(WIDTH-x,14),h=min(HEIGHT-y,22);
    for (int j=0;j<h;j++) {
        memcpy(save[j],surface+(y+j)*WIDTH+x,w*4);
        for (int i=0;i<w && shape[j][i];i++) if (shape[j][i]!=' ')
            pixel(x+i,y+j,shape[j][i]=='x'?0x0b111c:INK);
    }
    present((Rect){x,y,w,h});
    for (int j=0;j<h;j++) memcpy(surface+(y+j)*WIDTH+x,save[j],w*4);
}
void desktop_key(int code) {
    if (code==27 && (input.modifiers&SHIFT)) {show_desktop();return;}
    if (code==KEY_F9) {music_toggle();return;}
    if ((code==KEY_F10 || code==KEY_F11) && (input.modifiers&SHIFT)) {
        music_skip(code==KEY_F11?1:-1);
        return;
    }
    if (code==KEY_F10 || code==KEY_F11) {
        music_volume(music_level()+(code==KEY_F11?5:-5));
        repaint();
        return;
    }
    if ((code=='k' && (input.modifiers&CTRL)) || (code==' ' && (input.modifiers&ALT))) {
        search_toggle(input.modifiers&SHIFT);
        return;
    }
    if ((code>=KEY_F1 && code<=KEY_F8) || code==KEY_F12) quick_close();
    if (quick_active()) {quick_key(code);return;}
    if (code==KEY_F12) {open_app(input.modifiers&CTRL?STAGE:LIBRARY);return;}
    if (code>=KEY_F1 && code<=KEY_F8) {open_app(code-KEY_F1);return;}
    if (code==27 && menu) {menu=false;repaint();return;}
    if (menu) return;
    if (code==9 && (input.modifiers&ALT) && count>1) {open_app(z[0]);return;}
    if (filename_open(front())) {filename_key(code);return;}
    if (front()==NOTES && sketch_key(code)) return;
    if (code==27 && front()==NOTES && find_visible()) {find_close();repaint_app(NOTES);return;}
    if (code==27 && front()==FILES && card_visible()) {card_keypress(27);return;}
    if (code==27 && count) {close_app(front());return;}
    if (!count) {
        if (code=='=') {search_toggle(true);return;}
        if (code==13 || code==32) {open_app(TERM);return;}
        if (code>=32 && code<127) open_app(TERM);
    }
    if (count) app_key(front(),code);
}
void desktop_mouse(void) {
    static bool held,selecting,volume,drawing,testing,moving_clock;
    int x=input.x,y=input.y;
    bool down=input.buttons&1,press=down && !held;
    held=down;
    if (hover!=dock_id(x,y) || menu) {hover=dock_id(x,y);repaint();}
    if (!down) {drag=-1;selecting=volume=drawing=testing=moving_clock=false;}
    if (quick_active()) {
        selecting=volume=drawing=testing=moving_clock=false;
        if (press) quick_click(x,y);
        else if (!down) quick_hover(x,y);
        return;
    }
    if (volume) {set_level(x);return;}
    if (moving_clock) {clock_move(x,y);return;}
    if (drawing && front()==STAGE) {
        stage_drag(x-windows[STAGE].r.x-2,y-windows[STAGE].r.y-41);
        return;
    }
    if (testing && front()==NOTES && sketch_open()) {
        sketch_drag(x-windows[NOTES].r.x-2-NOTES_WIDTH,y-windows[NOTES].r.y-41);
        return;
    }
    if (selecting && front()==NOTES) {
        notes_drag(x-windows[NOTES].r.x-2,y-windows[NOTES].r.y-41);
        return;
    }
    if (drag>=0 && down) {
        Rect *r=&windows[drag].r;
        r->x=clamp(x-dx,0,WIDTH-r->w);
        r->y=clamp(y-dy,BAR,DOCK_Y-r->h);
        repaint();
        return;
    }
    if (!press) return;
    if (inside(search_button,x,y)) {search_toggle(false);return;}
    if (y<BAR && (x<140 || x>=953)) {stage_blur();menu=!menu;repaint();return;}
    if (menu) {
        menu=false;repaint();
        if (inside((Rect){18,50,219,35*(APP_COUNT+2)},x,y)) {
            int id=(y-50)/35;
            if (id==APP_COUNT) reboot();
            else if (id==APP_COUNT+1) power_down();
            else open_app(id);
        }
        return;
    }
    if (audio_ready() && inside(media_bar,x,y)) {
        if (x<434) music_toggle();
        else if (x<552) open_app(MUSIC);
        else if (x<=634) {volume=true;set_level(x);}
        else open_app(SETTINGS);
        return;
    }
    if (y<BAR && x>=800 && x<=852) {input.ru=!input.ru;repaint();return;}
    if (hover>=0) {
        if (hover==front()) close_app(hover);else open_app(hover);
        return;
    }
    for (int i=count-1;i>=0;i--) {
        int id=z[i];
        Rect r=windows[id].r;
        if (!inside(r,x,y)) continue;
        if (id!=STAGE || i!=count-1) open_app(id);
        if (y<r.y+41) {
            if (id==STAGE && x>=r.x+r.w-43) stage_close();
            else if (x>=r.x+r.w-86) close_app(id);
            else {drag=id;dx=x-r.x;dy=y-r.y;}
        } else {
            drawing=id==STAGE && y>=r.y+98;
            testing=id==NOTES && !filename_open(id) && sketch_open() &&
                x>=r.x+2+NOTES_WIDTH && y>=r.y+97 && y<r.y+289;
            selecting=id==NOTES && !filename_open(id) && x<r.x+2+NOTES_WIDTH &&
                notes_in_text(y-r.y-41);
            app_click(id,x-r.x-2,y-r.y-41);
        }
        return;
    }
    moving_clock=clock_grab(x,y);
}
void desktop_init(void) {
    if (!video_init()) return;
    wall=pages(SCREEN_BYTES/PAGE);
    if (!wall) panic("wallpaper allocation");
    background(preferences.theme);
    clock_update(stamp,date);
    input_init();
    desktop_update();
}
void desktop_update(void) {
    static uint64_t next_clock;
    static int prevx=-1,prevy;
    bool beat=music_tick();
    if (!wall) return;
    input_poll();
    if (ticks>=next_clock) {
        if (clock_update(stamp,date)) repaint();
        next_clock=ticks+HZ;
    }
    if (deadline && ticks>=deadline) {deadline=0;repaint();}
    quick_tick();
    app_tick();
    if (beat && visible(MUSIC) && front()==MUSIC) repaint_app(MUSIC);
    bool mini=beat && preferences.meters && !dirty;
    if (mini) {meters();present((Rect){436,8,42,20});}
    bool moved=input.x!=prevx || input.y!=prevy;
    if (moved && !dirty && !client_dirty && focused(STAGE)) {
        int x=windows[STAGE].r.x+2,y=windows[STAGE].r.y+41;
        stage_hover(input.x-x,input.y-y,prevx-x,prevy-y);
    }
    bool redraw=dirty || sketch_dirty || (client_dirty && count);
    if (dirty) {
        render();
        present((Rect){0,0,WIDTH,HEIGHT});
    } else {
        if (client_dirty && count) {
            int id=front();
            Rect r=windows[id].r;
            Rect content={r.x+2,r.y+41,r.w-4,r.h-48};
            clip(content);
            // The clipped client touches three border pixels per bottom
            // corner. Keep the same rounded interior as a full repaint.
            roundbox(r.x+1,r.y+1,r.w-2,r.h-2,13,PANEL);
            app_draw(id,content.x,content.y,content.w,content.h);
            unclip();
            present(content);
        } else if (sketch_dirty && focused(NOTES) && sketch_open()) {
            Rect r=windows[NOTES].r;
            sketch_refresh(r.x+2+NOTES_WIDTH,r.y+41);
        }
        if (moved && prevx>=0) present((Rect){prevx,prevy,14,22});
    }
    if (input.mouse && (redraw || moved || (mini && input.y<BAR))) pointer(input.x,input.y);
    prevx=input.x;prevy=input.y;
    dirty=client_dirty=sketch_dirty=false;
}

void gfx_bench(void) {
    if (!wall) {console("no display");return;}
    uint64_t start=cycles();
    for (unsigned i=0;i<8;i++) {
        render();
        present((Rect){0,0,WIDTH,HEIGHT});
        audio_service();
    }
    uint64_t elapsed=cycles()-start;
    logf("GFX frames=8 tsc=%U\n",elapsed);
    repaint();
}
