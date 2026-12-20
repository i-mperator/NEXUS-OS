#pragma once
#include "task.h"
bool stage_attach(Task *p);
void stage_expect(int compiler);
bool stage_loading(void);
void stage_handoff(Task *compiler,Task *child);
void stage_detach(Task *p);
void stage_swap(Task *p,const uint8_t *pixels);
bool stage_wake(Task *p);
bool stage_chime(Task *p,uint64_t mask);
bool stage_phrase(Task *p,uint64_t address);
bool stage_inks(Task *p,uint64_t address);
const uint32_t *stage_colors(const Task *p);
void stage_draw(int x,int y,int w,int h);
void stage_key(int code);
void stage_direction(int code,bool down);
void stage_blur(void);
void stage_close(void);
void stage_show(Task *task);
void stage_click(int x,int y);
void stage_drag(int x,int y);
void stage_hover(int x,int y,int oldx,int oldy);
void stage_pointer(Task *p,unsigned x,unsigned y,bool press);
unsigned stage_input(Task *p);
void stage_status(void);
