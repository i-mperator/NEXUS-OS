#pragma once
#include "editor.h"

/* Palette calculator. All positions are relative to the palette origin. */
enum { QUERY_COLS=52,QUICK_W=636,RESULT_H=344 };
void evaluate_begin(TextField *query,bool selection);
void evaluate_cancel(void);
void evaluate_schedule(void);
void evaluate_tick(TextField *query);
bool evaluate_key(TextField *query,int code);
void evaluate_click(TextField *query,int x,int y);
void evaluate_draw(int left,int top,const TextField *query);
