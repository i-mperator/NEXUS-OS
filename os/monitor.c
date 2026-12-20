#include "stage.h"
#include "ui.h"
#include "music.h"

enum { ROWS=8, TOP=135, LINE_H=32, ACTIONS=439, HISTORY=48 };
static unsigned chosen,ordered[TASK_LIMIT],shown[ROWS],confirm;
static uint64_t valid_until;
static unsigned history[HISTORY],head,usage[TASK_LIMIT],seen[TASK_LIMIT],total_usage;

/* TSC share inside arch_run, including the two privilege transitions.
 * The total also includes tasks which exited between samples. */
static unsigned percent(uint64_t part,uint64_t whole) {
    if (!whole) return 0;
    if (part>=whole) return 100;
    return (part*100+whole/2)/whole;
}
void monitor_tick(void) {
    static uint64_t next,cpu,time,samples[TASK_LIMIT];
    if (ticks<next) return;
    next=ticks+HZ/4;
    uint64_t now=cycles(),duration=now-time;
    total_usage=time?percent(user_cycles-cpu,duration):0;
    history[head]=total_usage;
    head=(head+1)%HISTORY;
    for (unsigned i=0;i<TASK_LIMIT;i++) {
        const Task *p=&tasks[i];
        uint64_t previous=p->pid==seen[i]?samples[i]:0;
        usage[i]=percent(p->elapsed-previous,duration);
        seen[i]=p->pid;
        samples[i]=p->elapsed;
    }
    time=now;cpu=user_cycles;
    if (!focused(MONITOR) || ticks>=valid_until) confirm=0;
    if (visible(MONITOR)) repaint_app(MONITOR);
}
static unsigned order(void) {
    unsigned n=0;
    for (unsigned i=0;i<TASK_LIMIT;i++) if (tasks[i].state) {
        unsigned j=n++;
        while (j && ordered[j-1]>tasks[i].pid) {
            ordered[j]=ordered[j-1];j--;
        }
        ordered[j]=tasks[i].pid;
    }
    for (unsigned i=0;i<n;i++) if (ordered[i]==chosen) return i;
    chosen=n?ordered[0]:0;
    confirm=0;
    return 0;
}
static void choose(int index) {
    if (active_tasks) chosen=ordered[clamp(index,0,(int)active_tasks-1)];
    confirm=0;
}
static void create(const char *name,unsigned arg) {
    int pid=spawn(name,arg);
    if (pid>0) chosen=pid;
    else popup("Не удалось запустить процесс");
}
static void stop(unsigned pid) {
    if (!task_lookup(pid)) {confirm=0;return;}
    if (confirm==pid && ticks<valid_until) {
        kill_task(pid);
        confirm=0;
    } else {
        chosen=confirm=pid;
        valid_until=ticks+HZ*3;
    }
}
void monitor_key(int key) {
    if (key==KEY_DEL) {stop(chosen);return;}
    confirm=0;
    if (key=='t') {create("ticker",30);return;}
    if (key=='s') {create("stress",200);return;}
    Task *p=task_lookup(chosen);
    if (key=='p') {if (p) task_pause(chosen,!p->paused);return;}
    if (key==13) {stage_show(p);return;}
    int index=order();
    if (key==KEY_UP) choose(index-1);
    if (key==KEY_DOWN) choose(index+1);
    if (key==KEY_HOME) choose(0);
    if (key==KEY_END) choose(TASK_LIMIT-1);
    if (key==KEY_PGUP) choose(index-ROWS);
    if (key==KEY_PGDN) choose(index+ROWS);
}
void monitor_click(int x,int y) {
    if (y>=ACTIONS && y<ACTIONS+32) {
        if (x>=20 && x<149) monitor_key('s');
        if (x>=157 && x<289) monitor_key('t');
        if (x>=297 && x<436) monitor_key('p');
        if (x>=444 && x<558) monitor_key(13);
        if (x>=584 && x<628) monitor_key(KEY_PGUP);
        if (x>=700 && x<744) monitor_key(KEY_PGDN);
        return;
    }
    if (y<TOP || y>=TOP+ROWS*LINE_H || x<14 || x>=752) return;
    // Never derive a PID by recounting live tasks under the mouse pointer.
    unsigned pid=shown[(y-TOP)/LINE_H];
    if (!pid || !task_lookup(pid)) {confirm=0;return;}
    chosen=pid;
    if (x>=672) stop(pid);
    else confirm=0;
}
void monitor_cancel(void) {confirm=0;}
static void header(int x,int y,int w) {
    char buf[96];
    unsigned total=mem_total(),used=total-mem_free();
    text(x+22,y+13,TITLE,INK,"Память");
    fmt(buf,sizeof(buf),"%u / %u КиБ",used*4,total*4);
    text(x+22,y+42,MONO,INK,buf);
    roundbox(x+22,y+75,198,6,3,EDGE);
    roundbox(x+22,y+75,max(4,198*used/total),6,3,MINT);
    box(x+246,y+17,1,69,EDGE);
    text(x+271,y+13,TITLE,INK,"Программы");
    fmt(buf,sizeof(buf),"%u%%",total_usage);
    text(x+464-text_width(MONO,buf),y+16,MONO,MINT,buf);
    for (unsigned i=0;i<HISTORY;i++) {
        int h=1+history[(i+head)%HISTORY]*38/100;
        box(x+271+i*4,y+81-h,3,h,h<2?EDGE:MINT);
    }
    box(x+491,y+17,1,69,EDGE);
    text(x+514,y+13,TITLE,INK,"Система");
    fmt(buf,sizeof(buf),"%U с   /   %u из %u задач",ticks/HZ,active_tasks,TASK_LIMIT);
    text(x+514,y+43,BODY,INK,buf);
    fmt(buf,sizeof(buf),"PIT %u Гц    %s    %s",HZ,has_nx()?"NX":"",audio_ready()?"AC97":"");
    text(x+514,y+70,SMALL,MUTED,buf);
    box(x+18,y+100,w-36,1,EDGE);
}
void monitor_draw(int x,int y,int w,int h) {
    unsigned index=order(),base=index/ROWS*ROWS;
    const Task *selected=task_lookup(chosen);
    header(x,y,w);
    const int columns[]={22,85,306,416,489,563};
    const char *names[]={"PID","Программа","Состояние","КиБ","Доля","Кванты"};
    for (unsigned i=0;i<COUNT(columns);i++) text(x+columns[i],y+111,SMALL,MUTED,names[i]);
    char buf[128];
    memset(shown,0,sizeof(shown));
    for (unsigned i=0;i<ROWS && i+base<active_tasks;i++) {
        const Task *p=task_lookup(ordered[i+base]);
        if (!p) continue;
        shown[i]=p->pid;
        int ty=y+TOP+i*LINE_H;
        if (p==selected) roundbox(x+14,ty,w-28,30,7,0x263646);
        fmt(buf,sizeof(buf),"%u",p->pid);text(x+22,ty+5,MONO,INK,buf);
        text(x+85,ty+5,MONO,BLUE,p->name);
        const char *state=p->paused?"Пауза":p->state==SLEEPING?"Таймер":p->state==WAITING?"Экран":
            p->state==SENDING?"Отдаёт":p->state==RECEIVING?"Приём":p->state==CONNECTING?"Связь":"Готов";
        text(x+306,ty+5,BODY,p->paused?AMBER:p->state==RUNNING?MINT:MUTED,state);
        fmt(buf,sizeof(buf),"%u",p->frames*4);text(x+416,ty+5,MONO,INK,buf);
        unsigned slot=p-tasks;
        fmt(buf,sizeof(buf),"%u%%",seen[slot]==p->pid?usage[slot]:0);
        text(x+489,ty+5,MONO,INK,buf);
        fmt(buf,sizeof(buf),"%u",p->slices);text(x+563,ty+5,MONO,INK,buf);
        text(x+678,ty+5,BODY,RED,confirm==p->pid?"Точно?":"Стоп");
    }
    if (selected) {
        if (selected->channel.peer)
            fmt(buf,sizeof(buf),"#%u     Канал с #%u      Передано %u      Принято %u      Вызовы %u",
                chosen,selected->channel.peer->pid,selected->channel.sent,selected->channel.received,selected->syscalls);
        else fmt(buf,sizeof(buf),"#%u     Вызовы %u      Вытеснения %u      Кадры %u      Всего квантов %U",
            chosen,selected->syscalls,selected->preempts,selected->window.sequence,switches);
        text(x+22,y+404,SMALL,MUTED,buf);
    } else {
        center(x+w/2,y+224,TITLE,INK,"Нет пользовательских задач");
        center(x+w/2,y+261,BODY,MUTED,"Запусти нагрузку или таймер и наблюдай за процессами");
    }
    box(x+20,y+390,w-40,1,EDGE);
    button(x+20,y+ACTIONS,129,"Нагрузка",true);
    button(x+157,y+ACTIONS,132,"Таймер 30 с",false);
    if (selected) button(x+297,y+ACTIONS,139,selected->paused?"Продолжить":"Пауза",selected->paused);
    if (selected && selected->window.pixels) button(x+444,y+ACTIONS,114,"На сцену",false);
    if (active_tasks>ROWS) {
        button(x+584,y+ACTIONS,44,"←",false);
        button(x+700,y+ACTIONS,44,"→",false);
        fmt(buf,sizeof(buf),"%u / %u",base/ROWS+1,(active_tasks+ROWS-1)/ROWS);
        center(x+664,y+ACTIONS+8,SMALL,MUTED,buf);
    }
    text(x+21,y+h-30,SMALL,confirm?RED:MUTED,confirm?
        "Повтори Стоп или Delete в течение трёх секунд, чтобы завершить выбранную задачу":
        "Стрелки   Выбор      P   Пауза      Enter   На сцену      Delete × 2   Стоп      PgUp / PgDn   Страница");
}
