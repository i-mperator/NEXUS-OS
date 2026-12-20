#include "stage.h"
#include "sketch.h"
#include "editor.h"
#include "settings.h"
#include "music.h"
#include "ui.h"
#include "fs.h"
#include "task.h"
#include "card.h"

void button(int x,int y,int w,const char *label,bool active) {
    roundbox(x,y,w,32,8,active?AMBER:EDGE);
    center(x+w/2,y+6,BODY,active?BLACK:INK,label);
}
static int wrap(const char *s,int cols,int *offset) {
    const char *p=s;
    int n=0,col=0;
    offset[n++]=0;
    while (*p) {
        if (col==cols) {offset[n++]=p-s;col=0;}
        codepoint(&p);
        col++;
    }
    offset[n]=p-s;
    return n;
}
static void terminal_draw(int x,int y,int w,int h) {
    const Terminal *t=&terminal;
    box(x,y,w,h-32,BLACK);
    int cols=(w-32)/9,rows=(h-58)/20;
    unsigned stored=min(t->count,LINES),skip=min(stored,t->offset);
    int used=0,offset[LINE+2];
    for (unsigned i=skip;i<stored && used<rows;i++) {
        const char *s=t->text[(t->count-1-i)%LINES];
        used+=wrap(s,cols,offset);
    }
    int baseline=y+10+min(used,rows)*20;
    int py=baseline;
    for (unsigned i=skip;i<stored && py>y+10;i++) {
        const char *s=t->text[(t->count-1-i)%LINES];
        int pieces=wrap(s,cols,offset);
        Color color=starts(s,"nx> ")?AMBER:starts(s,"fault ")?RED:0xd9e6f4;
        for (int j=pieces-1;j>=0 && py>y+10;j--) {
            char piece[LINE+1];
            copystr(piece,offset[j+1]-offset[j]+1,s+offset[j]);
            py-=20;
            text(x+16,py,MONO,color,piece);
        }
    }
    int shift=max(0,(int)t->cursor-cols+6);
    text(x+16,baseline,MONO,AMBER,"nx> ");
    text(x+52,baseline,MONO,INK,t->input+shift);
    box(x+52+((int)t->cursor-shift)*9,baseline+2,2,17,AMBER);
    text(x+16,y+h-22,SMALL,MUTED,t->offset?"PgDn   К последним строкам":"Стрелки   История      PgUp   Прокрутка      Ctrl+L   Очистить");
}
void app_draw(int id,int x,int y,int w,int h) {
    switch (id) {
    case TERM: terminal_draw(x,y,w,h);break;
    case STAGE: stage_draw(x,y,w,h);break;
    case LIBRARY: library_draw(x,y,w,h);break;
    case MUSIC: music_draw(x,y,w,h);break;
    case VAULT: vault_draw(x,y,w,h);break;
    case FILES: files_draw(x,y,w,h);break;
    case NOTES: notes_draw(x,y,w,h);break;
    case MONITOR: monitor_draw(x,y,w,h);break;
    case ECHO: echo_draw(x,y);break;
    case SETTINGS: settings_draw(x,y,w);break;
    }
    if (filename_open(id)) filename_draw(x,y,w,h);
}
void app_click(int id,int x,int y) {
    if (filename_open(id)) {filename_click(x,y);return;}
    switch (id) {
    // The next N_PRESENT contains the result of this gesture. Redrawing
    // the previous frame here would delay delivery to the application.
    case STAGE: stage_click(x,y);return;
    case LIBRARY: library_click(x,y);break;
    case MUSIC: music_click(x,y);break;
    case VAULT: vault_click(x,y);break;
    case FILES: files_click(x,y);break;
    case NOTES: notes_click(x,y);break;
    case MONITOR: monitor_click(x,y);break;
    case ECHO: echo_click(x,y);break;
    case SETTINGS: settings_click(x,y);break;
    }
    repaint();
}
void app_key(int id,int key) {
    if (input.modifiers&CTRL && key==32) {input.ru=!input.ru;repaint();}
    else switch (id) {
    case TERM:
        if ((input.modifiers&CTRL) && (key=='v' || (key=='c' && (input.modifiers&SHIFT)))) {
            terminal_clipboard(key=='v');
            break;
        }
        if (input.modifiers&CTRL && key>='a' && key<='z') key-='a'-1;
        terminal_key(key);
        break;
    case STAGE: stage_key(key);return;
    case LIBRARY: library_key(key);break;
    case MUSIC: music_key(key);break;
    case VAULT: vault_key(key);break;
    case FILES: files_key(key);break;
    case NOTES: notes_key(key);break;
    case ECHO: echo_key(key);break;
    case MONITOR: monitor_key(key);break;
    case SETTINGS: settings_key(key);break;
    }
    repaint_app(id);
}
void app_tick(void) {
    static unsigned last,revision;
    monitor_tick();
    sketch_tick();
    if (card_visible() && focused(FILES)) card_tick();
    if (visible(TERM) && last!=terminal.revision) {last=terminal.revision;repaint_app(TERM);}
    if (visible(FILES) && revision!=fs_revision()) {revision=fs_revision();repaint_app(FILES);}
    static unsigned live,snaps;
    if (visible(VAULT) && (live!=fs_revision() || snaps!=fs_snapshot_changes())) {
        live=fs_revision();snaps=fs_snapshot_changes();repaint_app(VAULT);
    }

    if (visible(ECHO) && echo_tick()) repaint_app(ECHO);
}
