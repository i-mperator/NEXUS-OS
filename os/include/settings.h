#pragma once
#include "fs.h"
typedef struct {
    unsigned theme,ru,autoplay,volume,meters,cycle;
    unsigned clock_mode,clock_x,clock_y;
    char track[FILE_NAME];
    char wallpaper[FILE_NAME];
} Preferences;
extern Preferences preferences;
void settings_read(void);
void settings_save(void);
void settings_draw(int x,int y,int w);
void settings_click(int x,int y);
void settings_key(int key);
