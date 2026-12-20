#pragma once
#include "video.h"
#include "console.h"

enum App { TERM,FILES,NOTES,MONITOR,ECHO,SETTINGS,VAULT,MUSIC,LIBRARY,STAGE,APP_COUNT };
enum { CTRL=1,SHIFT=2,ALT=4 };
typedef struct {
    int x,y,buttons;
    unsigned modifiers;
    bool mouse,ru;
} Input;
extern Input input;
void input_init(void);
void input_poll(void);
void desktop_init(void);
void desktop_update(void);
void desktop_mouse(void);
void desktop_key(int code);
const char *app_name(int app);
void open_app(int app);
void close_app(int app);
void show_desktop(void);
void desktop_expand_notes(bool expand);
bool desktop_empty(void);
void repaint(void);
void popup(const char *msg);
void background(unsigned mode);
void app_draw(int id,int x,int y,int w,int h);
void app_key(int id,int key);
void app_click(int id,int x,int y);
void app_tick(void);
bool clock_update(char *stamp,char *date);
bool visible(int id);
unsigned current_theme(void);
void gfx_bench(void);
void repaint_app(int id);
void repaint_sketch(void);
bool focused(int id);
bool desktop_ready(void);
