#include "build.h"
#include "channel.h"
#include "ambient.h"
#include "desktop.h"
#include "stage.h"
#include "offer.h"
#include "art.h"
#include "fs.h"
#include "clock.h"
#include "settings.h"
#include "quick.h"

/* A user can pin any current canvas for this session. Only trusted sources
 * from the boot image can be restored automatically on the next boot. */
typedef struct {
    const char *key,*path;
    enum Kind kind;
    unsigned arg;
} Builtin;
static const Builtin scenes[]={
    {"pulse","pulse.nex",ROM_SOURCE,0},
    {"garden","garden.nex",ROM_SOURCE,0},
    {"koi","koi.nex",ROM_SOURCE,0},
    {"flock","flock",ROM_PROGRAM,0},
    {"dunes","dunes.nex",ROM_SOURCE,5},
    {"beacons","beacons.nex",ROM_SOURCE,1},
    {"harp","harp.nex",ROM_SOURCE,1},
    {"glass","glass.nex",ROM_SOURCE,0}
};
static Task *back;
static unsigned pending;
static char requested[FILE_NAME];
static bool managed;

static const Builtin *lookup(const char *key) {
    for (unsigned i=0;i<COUNT(scenes);i++) if (same(key,scenes[i].key)) return &scenes[i];
    return NULL;
}
bool ambient_valid(const char *key) {
    return lookup(key)!=NULL || card_key(key) || (fs_name_valid(key) && art_extension(key));
}
bool ambient_active(void) {return pending || back;}
bool ambient_has(const Task *p) {return p && p==back;}
const char *ambient_choice(void) {
    if (pending) return requested;
    if (art_builtin(back)) {
        if (offer_dirty(back)) return "";
        if (*offer_card(back)) return offer_current(back)?offer_card(back):"";
        if (*offer_name(back)) return offer_current(back)?offer_name(back):"";
        return "glass";
    }
    if (back && back->origin) {
        for (unsigned i=0;i<COUNT(scenes);i++) {
            const Builtin *b=scenes+i;
            if (b->kind==back->origin->kind && same(b->path,back->origin->name)) return b->key;
        }
    }
    return "";
}
static void cancel_request(void) {
    unsigned pid=pending;
    pending=0;
    requested[0]=0;
    if (pid) kill_task(pid);
}
static void replace(Task *task,bool system) {
    Task *old=back;
    bool stop=managed && old && old!=task && !offer_dirty(old);
    back=task;
    clock_choose(art_builtin(back)?offer_art(back):NULL);
    managed=system;
    if (stop) kill_task(old->pid);
    repaint();
    logf("WALL pid=%u\n",back?back->pid:0);
}
void ambient_reset(void) {
    cancel_request();
    replace(NULL,false);
}
void ambient_pin(Task *task) {
    if (!task || !task->window.pixels) return;
    cancel_request();
    if (back==task) {
        managed=false; // keep an explicitly detached canvas in the foreground
        replace(NULL,false);
    } else {
        task->window.events=0;
        task->window.motion=0;
        replace(task,false);
        show_desktop();
    }
}
bool ambient_start(const char *key) {
    const Builtin *b=lookup(key);
    if (!desktop_ready() || !ambient_valid(key)) return false;
    if (same(key,ambient_choice())) return true;
    cancel_request();
    int pid;
    if (!b) {
        pid=art_launch(key);
        if (pid<0) return false;
    } else {
        const Resource *source=rom_find(b->kind,b->path);
        if (!source) {popup("Нет программы для фона");return false;}
        pid=same(b->key,"harp")?channel_pair("@harp","@harmony",b->arg,0):
            b->kind==ROM_SOURCE?build_demo(source,b->arg):spawn(b->path,b->arg);
        if (pid<0) {popup("Не удалось запустить фон");return false;}
    }
    copystr(requested,sizeof(requested),key);
    pending=pid;
    repaint();
    return true;
}
void ambient_handoff(const Task *compiler,const Task *child) {
    if (pending==compiler->pid) pending=child->pid;
}
bool ambient_attach(Task *task) {
    if (pending!=task->pid) return false;
    pending=0;
    requested[0]=0;
    replace(task,true);
    return true;
}
void ambient_release(Task *task) {
    if (task==back) {
        back=NULL;
        clock_choose(NULL);
        managed=false;
        repaint();
        logf("WALL pid=0\n");
    }
    if (pending && task->pid==pending) {
        pending=0;
        requested[0]=0;
        popup("Живой фон недоступен");
    }
}
/* 8x integer scale. Center-crop to retain square pixels and a stable
 * horizon. Dim only a region around the desktop clock. */
bool ambient_draw(void) {
    if (!back || !back->window.sequence) return false;
    const uint8_t *pixels=back->window.pixels;
    const Color *colors=stage_colors(back);
    ClockPosition pos=clock_position();
    bool clock=preferences.clock_mode!=CLOCK_HIDDEN && !quick_active();
    int opacity=preferences.clock_mode==CLOCK_FIXED?202:132;
    for (int j=0;j<VIEW_H;j++) {
        Color *row=surface+j*8*WIDTH;
        for (int i=0;i<WIDTH/8;i++) {
            Color c=colors[pixels[j*VIEW_W+16+i]];
            int x=i-pos.x/8,y=j-pos.y/8;
            unsigned dim=clock?max(0,opacity-(x*x/8+y*y/4)):0;
            if (dim) c=blend(c,0x090e1b,dim);
            for (int k=0;k<8;k++) row[i*8+k]=c;
        }
        for (int k=1;k<8;k++) memcpy(row+k*WIDTH,row,WIDTH*sizeof(Color));
    }
    return true;
}
