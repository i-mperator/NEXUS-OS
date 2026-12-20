#pragma once
#include "video.h"
typedef struct {int x,y;} ClockPosition;
enum { CLOCK_AUTO,CLOCK_FIXED,CLOCK_HIDDEN };
bool clock_allowed(unsigned x,unsigned y);
ClockPosition clock_position(void);
void clock_choose(const uint8_t *art);
bool clock_grab(int x,int y);
void clock_move(int x,int y);
void clock_nudge(int dx,int dy);
void clock_draw(const char *stamp,const char *date,bool live);
