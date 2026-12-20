#include "editor.h"

enum { W=430,H=208,TOP=106 };
static struct {
    TextField field;
    NameAction accept;
    int owner;
    const char *title,*error;
} dialog;

void filename_begin(int owner,const char *title,const char *suggestion,NameAction accept) {
    dialog.owner=owner;
    dialog.title=title;
    dialog.accept=accept;
    dialog.error=NULL;
    field_set(&dialog.field,suggestion);
    repaint_app(owner);
}
void filename_cancel(void) {
    if (!dialog.accept) return;
    dialog.accept=NULL;
    repaint_app(dialog.owner);
}
bool filename_open(int owner) {return dialog.accept && dialog.owner==owner;}
void filename_key(int code) {
    if (!dialog.accept) return;
    if (code==27) {filename_cancel();return;}
    if (code==13) {
        const char *name=dialog.field.text;
        if (!fs_name_valid(name)) dialog.error="Проверь имя и первый символ";
        else {
            const char *err=dialog.accept(name);
            if (!err) {filename_cancel();return;}
            dialog.error=err;
        }
    } else {
        field_key(&dialog.field,code,true);
        dialog.error=NULL;
    }
    repaint_app(dialog.owner);
}
static int left(void) {return dialog.owner==FILES?87:dialog.owner==MUSIC?156:dialog.owner==LIBRARY?145:121;}
void filename_draw(int x,int y,int w,int h) {
    shade(x,y,w,h,0,0x030711,176);
    x+=left();y+=TOP;
    roundbox(x,y,W,H,15,0x445470);
    roundbox(x+1,y+1,W-2,H-2,14,PANEL);
    text(x+24,y+18,TITLE,INK,dialog.title);
    field_draw(&dialog.field,x+24,y+61,W-48,true);
    text(x+24,y+108,SMALL,dialog.error?RED:MUTED,dialog.error?dialog.error:
         "До 23 знаков   /   A–Z   a–z   0–9   точка   дефис   _");
    button(x+140,y+150,122,"Отмена",false);
    button(x+272,y+150,134,"Готово",true);
    text(x+24,y+158,SMALL,MUTED,"Esc   Отмена");
}
void filename_click(int x,int y) {
    x-=left();y-=TOP;
    if (inside((Rect){24,61,W-48,34},x,y)) field_click(&dialog.field,x-24);
    if (inside((Rect){140,150,122,32},x,y)) filename_cancel();
    if (inside((Rect){272,150,134,32},x,y)) filename_key(13);
    repaint_app(dialog.owner);
}
