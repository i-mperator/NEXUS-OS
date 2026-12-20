#pragma once
#include "desktop.h"

bool quick_active(void);
void quick_open(bool calculate,bool from_notes);
void quick_close(void);
void quick_tick(void);
void quick_key(int code);
void quick_hover(int x,int y);
void quick_click(int x,int y);
void quick_draw(void);
