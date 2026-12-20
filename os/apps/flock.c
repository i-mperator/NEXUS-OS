/* A fixed-point flock. Each bird observes the previous frame, so results
 * don't depend on the order in which the new positions are written. */
#include "api.h"
enum { W=VIEW_W,H=VIEW_H,COUNT=80,UNIT=256 };
typedef struct {int x,y,u,v;} Bird;
static Bird groups[2][COUNT];
static uint8_t sky[VIEW_BYTES],frame[VIEW_BYTES];
static unsigned random_state;
static unsigned random(void) {
    random_state=random_state*1664525u+1013904223u;
    return random_state>>16;
}
static int clamp(int x,int a,int b) {return x<a?a:x>b?b:x;}
static int sq(int x) {return x*x;}
static int wave(int t,int half) {
    int u=(unsigned)t%(2*half);
    if (u>half) u=2*half-u;
    return u-half/2;
}
static void reset(unsigned seed) {
    random_state=seed+1729;
    for (int i=0;i<COUNT;i++)
        groups[0][i]=(Bird){(10+random()%140)*UNIT,(8+random()%52)*UNIT,
                            (int)(random()%360)-180,(int)(random()%320)-160};
    for (int x=0;x<W;x++) for (int y=0;y<H;y++) {
        int d=sq(x-116)+sq(y-39);
        int color=4+y/3+(int)(random()%5);
        if (random()%520==0 && y<55) color=86;
        if (d<1250) color=133+(1250-d)/22+random()%4;
        if (d<19*19) color=249-y/2;
        if (y>60+wave(x+17,42)/2+(int)(random()%3)) color=28+y/10;
        if (y>68+wave(x,38)/2+wave(x,11)/3) color=14+y/14;
        if (y>77) {
            color=14+(random()%11);
            if (sq(x-116)<330+(int)(random()%600)) color=137+random()%58;
        }
        if (y>91+wave(x,71)/7+(int)(random()%3)) color=2;
        sky[y*W+x]=color;
    }
}
static void plot(int x,int y,int c) {
    if ((unsigned)x<W && (unsigned)y<H) frame[y*W+x]=c;
}
static void draw(Bird b,int wing) {
    int x=b.x/UNIT,y=b.y/UNIT;
    int color=sky[y*W+x]>127?2:232;
    plot(x,y,color);
    plot(x+1,y+wing,color);
    plot(x-1,y+wing,color);
}
static Bird step(Bird *group,int i,int tx,int ty,int scatter) {
    Bird b=group[i];
    int ax=0,ay=0,sx=0,sy=0,du=0,dv=0,n=0;
    for (int j=0;j<COUNT;j++) if (i!=j) {
        Bird f=group[j];
        int dx=f.x-b.x,dy=f.y-b.y;
        int d=sq(dx/UNIT)+sq(dy/UNIT);
        if (d>196) continue;
        n++;
        ax+=dx;ay+=dy;
        du+=f.u-b.u;dv+=f.v-b.v;
        if (d<13) {sx-=dx;sy-=dy;}
    }
    int dx=tx*UNIT-b.x,dy=ty*UNIT-b.y;
    if (scatter) {dx=-dx*3;dy=-dy*3;}
    if (n) {
        b.u+=(du/7+ax/80)/n+sx/13;
        b.v+=(dv/7+ay/80)/n+sy/13;
    }
    b.u+=dx/420+(int)(random()%9)-4;
    b.v+=dy/420+(int)(random()%9)-4;
    if (b.x<10*UNIT) b.u+=61;
    if (b.x>(W-10)*UNIT) b.u-=61;
    if (b.y<7*UNIT) b.v+=66;
    if (b.y>69*UNIT) b.v-=66;
    b.u=clamp(b.u,-312,312);b.v=clamp(b.v,-256,256);
    b.x=clamp(b.x+b.u,UNIT,(W-2)*UNIT);
    b.y=clamp(b.y+b.v,UNIT,75*UNIT);
    return b;
}
int main(unsigned seed) {
    if (call(N_WINDOW,0,0,0)) {say("flock requires graphics");return 1;}
    unsigned tick=0,keys=0,scatter=0;
    int tx=80,ty=36,follow=1;
    reset(seed);
    for (;;) {
        if (keys&KEYBIT_RESET) {reset(seed);tick=scatter=0;follow=1;}
        if (keys&KEYBIT_ACTION) scatter=16;
        if (keys&KEYBIT_ENTER) follow=1;
        if (keys&KEYBIT_MOUSE) {tx=(keys>>8)&255;ty=(keys>>16)&255;follow=0;}
        if (keys&15) {
            follow=0;
            tx+=7*(!!(keys&KEYBIT_RIGHT)-!!(keys&KEYBIT_LEFT));
            ty+=5*(!!(keys&KEYBIT_DOWN)-!!(keys&KEYBIT_UP));
        }
        if (follow) {tx=80+wave(tick/2,112);ty=36+wave(tick/3,43);}
        tx=clamp(tx,3,W-4);ty=clamp(ty,3,72);
        for (int j=0;j<VIEW_BYTES;j++) frame[j]=sky[j];
        Bird *group=groups[tick%2],*out=groups[1-tick%2];
        for (int i=0;i<COUNT;i++) {
            out[i]=step(group,i,tx,ty,scatter);
            draw(out[i],(int)((tick/4+i)%3)-1);
        }
        if (!follow) for (int j=-3;j<=3;j++) {
            if (j>=-1 && j<=1) continue;
            plot(tx+j,ty,127);plot(tx,ty+j,127);
        }
        if (scatter) scatter--;
        tick++;
        uint64_t event=call(N_PRESENT,(uintptr_t)frame,VIEW_BYTES,0);
        if (event==UINT64_MAX) return 2;
        keys=event;
    }
}
