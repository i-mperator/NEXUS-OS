#include "sketch.h"
#include "build.h"
#include "document.h"
#include "stage.h"
#include "music.h"
#include "palette.h"

enum Result {NONE,NUMBER,PICTURE,ANIMATION,SCORE};
enum {LEFT=8,TOP=56,PICTURE_PAGES=(FRAME_SIZE+PAGE-1)/PAGE};
static struct {
    bool open,automatic,manual,failed,carry,editing;
    TextField field;
    unsigned completed;
    uint8_t state[STATE_SIZE];
    uint64_t pending;
    unsigned compiler,candidate,live;
    enum Result kind;
    uint8_t *picture;
    uint8_t score[SCORE_STEPS];
    unsigned value,tempo,bar;
    bool signed_result,negative_input;
    const char *status;
} trial;
bool sketch_open(void) {return trial.open;}
bool sketch_owns(const Task *p) {
    return p && p->pid && (p->pid==trial.candidate || p->pid==trial.live);
}
static void status(const char *msg,bool failed) {
    trial.status=msg;
    trial.failed=failed;
    repaint_app(NOTES);
}
static void cancel(void) {
    unsigned candidate=trial.candidate,compiler=trial.compiler;
    trial.compiler=trial.candidate=trial.pending=0;
    if (compiler) kill_task(compiler);
    if (candidate) kill_task(candidate);
}
static void clear(void) {
    if (trial.picture) release(trial.picture,PICTURE_PAGES);
    trial.picture=NULL;
    unsigned pid=trial.live;
    trial.live=0;
    if (pid) kill_task(pid);
    trial.kind=NONE;
    trial.completed=0;
}
void sketch_close(void) {
    if (!trial.open) return;
    cancel();
    clear();
    memset(&trial,0,sizeof(trial));
    desktop_expand_notes(false);
    logf("SKETCH closed\n");
}
static void run(bool manual) {
    if (!trial.open) {
        trial.open=true;
        desktop_expand_notes(true);
    }
    cancel();
    notes_clear_diagnostic();
    trial.manual=manual;
    int pid=build_draft(note.name,note.data,note.len,note.argument);
    if (pid<0) {status("Нет места для компилятора",true);return;}
    trial.compiler=pid;
    logf("SKETCH compile=%u n=%u bytes=%u\n",trial.compiler,note.argument,note.len);
    status("Сборка в памяти…",false);
}
void sketch_run(void) {run(true);}
void sketch_changed(void) {
    if (!trial.open) return;
    cancel();
    if (trial.automatic) trial.pending=ticks+80;
    status("Черновик изменён",false);
}
void sketch_tick(void) {
    if (trial.pending && !trial.editing && ticks>=trial.pending && focused(NOTES) &&
        !filename_open(NOTES) && !find_visible()) run(false);
}
void sketch_handoff(unsigned compiler,unsigned child) {
    if (compiler!=trial.compiler) return;
    trial.compiler=0;
    trial.candidate=child;
    logf("SKETCH test=%u\n",child);
    status("Запуск…",false);
}
void sketch_diagnostic(unsigned compiler,const BuildError *error) {
    if (trial.compiler!=compiler) return;
    trial.compiler=0;
    bool jump=trial.manual && focused(NOTES) && !filename_open(NOTES) && !find_visible();
    notes_mark_error(error,jump);
    status(trial.kind?"Ошибка. Оставлена прошлая версия":"Ошибка сборки",true);
    logf("SKETCH diagnostic offset=%u\n",error->offset);
}
void sketch_filter_hint(Task *p) {
    if (p->pid!=trial.candidate) return;
    trial.candidate=0;
    status("Для фильтра нажми Ctrl+Shift+Enter",true);
}
void sketch_release(Task *p) {
    if (!p->pid || !trial.open) return;
    if (p->pid==trial.compiler || p->pid==trial.candidate) {
        trial.compiler=trial.candidate=0;
        status(trial.kind?"Нет результата. Осталась прошлая версия":"Программа не вернула результат",true);
        logf("SKETCH failed=%u kept=%u\n",p->pid,trial.live);
    } else if (p->pid==trial.live) {
        trial.live=trial.completed=0;
        trial.kind=NONE;
        status("Сцена завершена",false);
    }
}
/* Only a completed value, raster, score or first frame may retire an
 * earlier result. Candidate processes never own a normal desktop window. */
static void accept(Task *p,enum Result kind) {
    clear();
    trial.candidate=0;
    trial.kind=kind;
    status("Готово",false);
    logf("SKETCH ready=%u type=%u\n",p->pid,(unsigned)kind);
}
void sketch_result(Task *p,unsigned n,bool is_signed) {
    accept(p,NUMBER);
    trial.value=n;
    trial.signed_result=is_signed;
    logf(is_signed?"SKETCH number=%d\n":"SKETCH number=%u\n",n);
}
bool sketch_frame(Task *p,const uint8_t *pixels) {
    uint8_t *copy=pages(PICTURE_PAGES);
    if (!copy) return false;
    memcpy(copy,pixels,FRAME_SIZE);
    accept(p,PICTURE);
    trial.picture=copy;
    logf("SKETCH frame=%08x\n",crc32(copy,FRAME_SIZE));
    return true;
}
void sketch_score(Task *p,const uint8_t *notes,unsigned bpm) {
    accept(p,SCORE);
    memcpy(trial.score,notes,SCORE_STEPS);
    trial.tempo=bpm>=60 && bpm<=180?bpm:104;
    trial.bar=0;
    logf("SKETCH score=%08x bpm=%u\n",crc32(notes,SCORE_STEPS),trial.tempo);
}
/* Snapshot only after the application has painted its whole frame.
 * Never sample a preempted update halfway through changing the buffer. */
static void snapshot(Task *p) {
    if (trial.carry && p && p->state==WAITING &&
        user_copy(p,trial.state,STATE_ADDR,STATE_SIZE,false)) trial.completed=p->window.sequence;
    else trial.completed=0;
}
uint64_t sketch_prepare(Task *p) {
    if (p->pid!=trial.candidate || !trial.carry || !trial.live || !trial.completed) return 0;
    if (!user_copy(p,trial.state,STATE_ADDR,STATE_SIZE,true)) return UINT64_MAX;
    p->window.sequence=trial.completed;
    logf("SKETCH carry old=%u new=%u frame=%u\n",trial.live,p->pid,trial.completed);
    return (uint64_t)trial.completed<<32;
}
void sketch_present(Task *p) {
    if (p->pid==trial.candidate) {
        accept(p,ANIMATION);
        trial.live=p->pid;
    }
    p->state=WAITING;
    snapshot(p);
    p->wake=ticks+5;
    repaint_sketch();
}
bool sketch_wake(Task *p) {
    if (p->pid!=trial.live || !focused(NOTES) || filename_open(NOTES)) return false;
    p->frame.rax=stage_input(p)|((uint64_t)music_lights()<<36);
    return true;
}
static void activate(void) {
    if (trial.kind==PICTURE) echo_frame(trial.picture);
    else if (trial.kind==SCORE) music_receive(trial.score,trial.tempo,note.name);
    else if (trial.kind==ANIMATION) {
        Task *p=task_lookup(trial.live);
        trial.live=0;
        sketch_close();
        stage_show(p);
    }
}
static void pointer(int x,int y,bool press) {
    Task *p=task_lookup(trial.live);
    if (!p || !inside((Rect){LEFT,TOP,FRAME_W,FRAME_H},x,y)) return;
    stage_pointer(p,(x-LEFT)/2,(y-TOP)/2,press);
}
void sketch_drag(int x,int y) {pointer(x,y,false);}
static void enter_argument(void) {
    char text[16];
    fmt(text,sizeof(text),trial.negative_input?"%d":"%u",note.argument);
    field_set(&trial.field,text);
    trial.editing=true;
}
void sketch_blur(void) {trial.editing=false;}
bool sketch_key(int code) {
    if (!trial.open) return false;
    bool ctrl=input.modifiers&CTRL;
    if (ctrl && code=='r' && (input.modifiers&SHIFT)) {
        sketch_close();
        return true;
    }
    if (ctrl && code=='l') enter_argument();
    else if (!trial.editing) return false;
    else if (code==27 || code==9) sketch_blur();
    else if (code==13 || (code=='r' && ctrl)) {
        if (!parse_argument(trial.field.text,&note.argument)) popup("Введи число i32 или u32");
        else {
            trial.negative_input=trial.field.text[0]=='-';
            sketch_blur();sketch_run();
        }
    } else if (code<32 || code>126 || ctrl || code=='-' || (code>='0' && code<='9')) {
        TextField next=trial.field;
        field_key(&next,code,true);
        if (strlen(next.text)<=10u+(next.text[0]=='-')) trial.field=next;
    }
    repaint_app(NOTES);
    return true;
}
void sketch_click(int x,int y) {
    if (trial.editing && y>=292 && y<324) {
        if (x>=202 && x<328) {sketch_key(13);return;}
        if (x>=8 && x<194) {field_click(&trial.field,x-8);return;}
    }
    sketch_blur();
    if (y>=12 && y<44) {
        if (x>=131 && x<225) {
            trial.automatic=!trial.automatic;
            trial.pending=trial.automatic?ticks+80:0;
        }
        if (x>=233 && x<328) sketch_close();
        return;
    }
    if (y>=TOP && y<TOP+FRAME_H) {pointer(x,y,true);return;}
    if (trial.live && y>=250 && y<285 && x>=188 && x<328) {
        trial.carry=!trial.carry;
        snapshot(task_lookup(trial.live));
        status(trial.carry?"Следующий запуск продолжит сцену":"Следующий запуск начнётся с нуля",false);
    }
    if (y>=292 && y<324) {
        if (x>=46 && x<156) {enter_argument();return;}
        if ((x>=8 && x<46) || (x>=156 && x<194)) {
            unsigned step=input.modifiers&SHIFT?10:1;
            uint32_t bias=trial.negative_input?0x80000000u:0;
            uint32_t n=note.argument^bias;
            if (x<46) n=n>step?n-step:0;
            else if (UINT32_MAX-n>=step) n+=step;
            note.argument=n^bias;
            sketch_changed();
        }
        if (x>=202 && x<328) {
            if (trial.candidate || trial.compiler) {cancel();status("Остановлено",false);}
            else sketch_run();
        }
    }
    if (y>=340 && y<372) {
        Task *p=task_lookup(trial.live);
        if (p) {
            if (x>=8 && x<80) task_pause(p->pid,!p->paused);
            if (x>=88 && x<150) p->window.events|=KEYBIT_ACTION;
            if (x>=158 && x<212) p->window.events|=KEYBIT_ENTER;
        }
        if (trial.kind==SCORE) {
            if (x>=8 && x<52) trial.bar=(trial.bar+BARS-1)%BARS;
            if (x>=130 && x<174) trial.bar=(trial.bar+1)%BARS;
        }
        if (x>=220 && x<328) activate();
    }
}
static void draw_pixels(int x,int y,const uint8_t *pixels,int zoom,const Color *colors) {
    for (int j=0;j<FRAME_H/zoom;j++) {
        Color *row=surface+(y+j*zoom)*WIDTH+x;
        for (int i=0;i<FRAME_W/zoom;i++) {
            unsigned index=*pixels++;
            const uint8_t *rgb=palette+index*3;
            Color c=colors?colors[index]:((Color)rgb[0]<<16)|(rgb[1]<<8)|rgb[2];
            row[i*zoom]=c;
            if (zoom==2) row[i*zoom+1]=c;
        }
        if (zoom==2) memcpy(row+WIDTH,row,FRAME_W*sizeof(Color));
    }
}
static void draw_live(Task *p,int x,int y) {
    char buf[64];
    draw_pixels(x+LEFT,y+TOP,p->window.pixels,2,stage_colors(p));
    fmt(buf,sizeof(buf),"Кадр %u    /    PID %u",p->window.sequence,p->pid);
    if (text_width(SMALL,buf)>174) fmt(buf,sizeof(buf),"Кадр %u",p->window.sequence);
    box(x+8,y+253,177,27,PANEL);
    text(x+8,y+258,SMALL,MUTED,buf);
}
/* With no dirty editor text, dialog or overlays, only the frame and
 * its counter can change. Restore the pointer after the partial blit. */
void sketch_refresh(int x,int y) {
    Task *p=task_lookup(trial.live);
    if (!p) return;
    draw_live(p,x,y);
    present((Rect){x+LEFT,y+TOP,FRAME_W,280-TOP});
}
static void draw_music(int x,int y) {
    for (unsigned i=0;i<COLUMNS;i++) {
        unsigned chord=trial.score[trial.bar*COLUMNS+i];
        for (int j=0;j<NOTES_N;j++) roundbox(x+9+19*i,y+9+22*j,16,19,3,
            chord&(1u<<j)?(j<4?AMBER:MINT):i%4?0x1b2533:0x26374a);
    }
}
void sketch_draw(int x,int y,int h) {
    char buf[128];
    box(x-5,y+15,1,h-33,EDGE);
    text(x+10,y+18,TITLE,INK,"Проба NEX");
    button(x+131,y+12,94,trial.automatic?"Авто  ✓":"Авто",trial.automatic);
    button(x+233,y+12,95,"Закрыть",false);
    roundbox(x+LEFT-3,y+TOP-3,FRAME_W+6,FRAME_H+6,5,BLACK);
    Task *p=task_lookup(trial.live);
    const char *action=NULL;
    if (p) {
        draw_live(p,x,y);
        roundbox(x+188,y+253,140,26,6,trial.carry?0x193b38:0x263445);
        center(x+258,y+257,SMALL,trial.carry?MINT:INK,trial.carry?"✓ С памятью":"С начала");
        button(x+8,y+340,72,p->paused?"Далее":"Пауза",p->paused);
        button(x+88,y+340,62,"Space",false);
        button(x+158,y+340,54,"Enter",false);
        action="На сцену";
    } else if (trial.kind==PICTURE) {
        draw_pixels(x+LEFT,y+TOP,trial.picture,1,NULL);
        text(x+8,y+258,SMALL,MUTED,"Кадр   /   320 × 192");
        action="В Эхо";
    } else if (trial.kind==NUMBER) {
        fmt(buf,sizeof(buf),trial.signed_result?"%d":"%u",trial.value);
        bool wide=text_width(CLOCK,buf)>308;
        center(x+168,y+(wide?135:122),wide?DISPLAY:CLOCK,MINT,buf);
        fmt(buf,sizeof(buf),trial.signed_result?"i32    /    0x%08x":"u32    /    0x%08x",trial.value);
        text(x+8,y+258,SMALL,MUTED,buf);
    } else if (trial.kind==SCORE) {
        draw_music(x+LEFT,y+TOP);
        fmt(buf,sizeof(buf),"Партитура   /   %u BPM",trial.tempo);
        text(x+8,y+258,SMALL,MUTED,buf);
        button(x+8,y+340,44,"←",false);
        fmt(buf,sizeof(buf),"%u / 16",trial.bar+1);
        center(x+91,y+347,BODY,MUTED,buf);
        button(x+130,y+340,44,"→",false);
        action="В музыку";
    } else center(x+168,y+142,BODY,MUTED,trial.failed?"Проверь код":trial.compiler || trial.candidate?"Жду результат…":"Запусти код");
    if (action) button(x+220,y+340,108,action,false);
    if (trial.editing) field_draw(&trial.field,x+8,y+291,186,true);
    else {
        button(x+8,y+292,38,"-",false);
        fmt(buf,sizeof(buf),trial.negative_input?"%d":note.argument<10000000?"n = %u":"%u",note.argument);
        center(x+101,y+298,MONO,INK,buf);
        button(x+156,y+292,38,"+",false);
    }
    button(x+202,y+292,126,trial.editing?"Пуск":trial.compiler || trial.candidate?"Стоп":"Обновить",true);
    text(x+8,y+388,SMALL,trial.failed?RED:MINT,trial.status);
    text(x+8,y+h-22,SMALL,MUTED,trial.editing?"Enter   Пуск        Esc   Отмена":"Ctrl+R   Обновить     Ctrl+L   Аргумент");
}
