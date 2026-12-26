#pragma once
#include "ui.h"

void workshop_open(void);
void workshop_select(int index,bool source);
void workshop_close(void);
void workshop_key(int code);
void workshop_click(int x,int y);
void workshop_draw(int x,int y,int h);
void library_edit(const char *base);

typedef struct {
    const char *name,*title,*kind,*summary,*preview;
    unsigned arg;
    Color color;
} Sample;
const Sample *library_sample(unsigned index);
void library_launch(const Sample *item);
