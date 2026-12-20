#include "clock.h"
#include "desktop.h"
#include "settings.h"
#include "art.h"

/* Coordinates are the center of the time and date as a single unit. */
enum { MIN_X=128,MAX_X=WIDTH-128,MIN_Y=101,MAX_Y=611 };
static const ClockPosition choices[]={
    {782,299},{782,553},{782,136},{222,299},{222,553},{222,136},{512,553},{512,136},{512,299}
};
static unsigned preferred;
static int offset_x,offset_y;

bool clock_allowed(unsigned x,unsigned y) {
    return x>=MIN_X && x<=MAX_X && y>=MIN_Y && y<=MAX_Y;
}
ClockPosition clock_position(void) {
    if (preferences.clock_mode==CLOCK_FIXED)
        return (ClockPosition){preferences.clock_x,preferences.clock_y};
    return choices[preferred];
}
/* Use all four frames at once, so the clock does not follow a moving
 * light. Penalize both high values and large changes under the text. */
void clock_choose(const uint8_t *art) {
    preferred=0;
    if (!art) return;
    unsigned luma[INK_COUNT];
    for (unsigned i=0;i<INK_COUNT;i++) {
        const uint8_t *c=art+8+i*4;
        luma[i]=(3*c[2]+6*c[1]+c[0])/10;
    }
    unsigned best=~0u;
    for (unsigned i=0;i<COUNT(choices);i++) {
        unsigned value=0;
        for (int y=-64;y<=64;y+=32) for (int x=-96;x<=96;x+=32) {
            unsigned index=(choices[i].y+y)/32*ART_W+(choices[i].x+x)/32;
            const uint8_t *p=art+ART_DATA+index;
            int before=luma[p[(ART_FRAMES-1)*ART_W*ART_H]];
            for (int f=0;f<ART_FRAMES;f++) {
                int now=luma[p[f*ART_W*ART_H]];
                value+=now*now+(now-before)*(now-before);
                before=now;
            }
        }
        if (value<best) {best=value;preferred=i;}
    }
}
bool clock_grab(int x,int y) {
    ClockPosition pos=clock_position();
    if (preferences.clock_mode==CLOCK_HIDDEN ||
        !inside((Rect){pos.x-113,pos.y-58,226,116},x,y)) return false;
    offset_x=x-pos.x;
    offset_y=y-pos.y;
    return true;
}
static void place(int x,int y) {
    preferences.clock_x=clamp(x,MIN_X,MAX_X);
    preferences.clock_y=clamp(y,MIN_Y,MAX_Y);
    preferences.clock_mode=CLOCK_FIXED;
    repaint();
}
void clock_move(int x,int y) {
    ClockPosition pos=clock_position();
    if (x-offset_x!=pos.x || y-offset_y!=pos.y) place(x-offset_x,y-offset_y);
}
void clock_nudge(int dx,int dy) {
    ClockPosition pos=clock_position();
    place(pos.x+dx,pos.y+dy);
}
void clock_draw(const char *stamp,const char *date,bool live) {
    if (preferences.clock_mode==CLOCK_HIDDEN) return;
    ClockPosition pos=clock_position();
    /* A user can move the clock over the sun on a static background.
     * Live surfaces apply the same attenuation as they are expanded. */
    if (!live && preferences.clock_mode==CLOCK_FIXED) {
        for (int y=max(36,pos.y-132);y<min(676,pos.y+133);y++) {
            int dy=y-pos.y;
            int opacity=202-dy*dy/86;
            for (int x=max(0,pos.x-235);x<min(WIDTH,pos.x+236);x++) {
                int dx=x-pos.x,alpha=opacity-dx*dx/272;
                if (alpha<=0) continue;
                Color *pixel=surface+y*WIDTH+x;
                *pixel=blend(*pixel,0x090e1b,alpha);
            }
        }
    }
    center(pos.x,pos.y-60,CLOCK,INK,stamp);
    center(pos.x,pos.y+30,TITLE,INK,date);
}
