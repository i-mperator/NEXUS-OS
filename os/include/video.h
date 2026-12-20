#pragma once
#include "base.h"
enum { WIDTH=1024,HEIGHT=768,SCREEN_BYTES=WIDTH*HEIGHT*4 };
typedef uint32_t Color;
enum Face {BODY,TITLE,MONO,SMALL,DISPLAY,CLOCK};
typedef struct {int x,y,w,h;} Rect;
static inline bool inside(Rect r,int x,int y) {return x>=r.x && y>=r.y && x<r.x+r.w && y<r.y+r.h;}
enum {
    INK=0xf3f5fb,MUTED=0xa9b8cb,AMBER=0xffac69,MINT=0x65e3b2,
    PANEL=0x121921,EDGE=0x344354,BLACK=0x080e17,RED=0xff7970,BLUE=0x8dbff9
};
extern Color *surface;
bool video_init(void);
void present(Rect r);
Color blend(Color bg,Color fg,unsigned a);
void pixel(int x,int y,Color c);
void box(int x,int y,int w,int h,Color c);
void line(int x,int y,int X,int Y,Color c);
void circle(int x,int y,int r,Color c);
void roundbox(int x,int y,int w,int h,int radius,Color c);
void shade(int x,int y,int w,int h,int radius,Color c,int opacity);
int text_width(enum Face,const char *);
int text(int x,int y,enum Face,Color,const char *);
void center(int x,int y,enum Face,Color,const char *);
void icon(int id,int x,int y);
void logo(int x,int y,Color c);
/* An opaque interval of a higher layer can be skipped on each scanline. */
typedef struct {uint16_t left,right;} Span;
void video_cover(const Span *spans);
bool clip(Rect r);
void unclip(void);
int codepoint(const char **src);
bool font_line(const char *text,unsigned limit);
