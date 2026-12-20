#include "channel.h"
#include "stage.h"
#include "offer.h"
#include "sketch.h"
#include "ambient.h"
#include "filter.h"
#include "rom.h"
#include "music.h"
#include "build.h"
#include "fs.h"
#include "ui.h"
#include "console.h"
_Static_assert(HZ==USER_HZ,"ABI clock");

Task tasks[TASK_LIMIT];
unsigned active_tasks;
uint64_t switches,user_cycles;
static unsigned last_pid,cursor;

static void dispose(Task *p) {
    channel_release(p);
    build_release(p);
    sketch_release(p);
    filter_release(p);
    offer_release(p);
    ambient_release(p);
    stage_detach(p);
    image_release(&p->image);
}
static void destroy(Task *p) {
    dispose(p);
    active_tasks--;
    memset(p,0,sizeof(*p));
}
static void report_exit(const Task *p,unsigned status) {
    logf("EXIT pid=%u status=%u slices=%u preempt=%u calls=%u frames=%u tsc=%U\n",
         p->pid,status,p->slices,p->preempts,p->syscalls,p->window.sequence,p->elapsed);
}
static void activate(Task *p,const char *name,unsigned arg) {
    p->frames=p->image.frames;
    p->frame=(Frame){.ip=p->image.entry,.cs=UCODE,.flags=0x202,.sp=USER_END,.ss=UDATA,.rdi=arg};
    copystr(p->name,NAME_SIZE,name);
    p->pid=++last_pid;
    p->state=RUNNING;
    logf("EXEC pid=%u name=%s frames=%u cpl=3\n",p->pid,p->name,p->frames);
}
/* N_PUBLISH is terminal for builds with execution. Only the table slot
 * survives. PID, page tables, accounting and grants are those of a fresh
 * task. No other user code can run until the handoff is complete. */
void task_replace_compiler(Task *p,Image image,const char *name,unsigned arg,const uint8_t *elf,unsigned size) {
    Task compiler=*p;
    *p=(Task){.image=image};
    activate(p,name,arg);
    build_handoff(&compiler,p,elf,size);
    report_exit(&compiler,0);
    dispose(&compiler);
}
int spawn_elf(const char *name,const void *bytes,size_t size,unsigned arg) {
    for (unsigned i=0;i<TASK_LIMIT;i++) {
        Task *p=&tasks[i];
        if (p->state!=EMPTY) continue;
        if (!image_load(&p->image,bytes,size)) return -2;
        activate(p,name,arg);
        active_tasks++;
        return (int)p->pid;
    }
    return -3;
}
int spawn(const char *name,unsigned arg) {
    const Resource *r=rom_find(ROM_PROGRAM,name);
    if (r) {
        void *binary=rom_open(r);
        if (!binary) return -2;
        int result=spawn_elf(name,binary,r->size,arg);
        if (result>0) task_lookup(result)->origin=r;
        rom_drop(r,binary);
        return result;
    }
    int index=fs_find(name);
    if (index>=0) return spawn_elf(name,fs_data(index),fs_info(index)->size,arg);
    return -1;
}
Task *task_lookup(unsigned pid) {
    for (unsigned i=0;i<TASK_LIMIT;i++)
        if (tasks[i].state && tasks[i].pid==pid) return &tasks[i];
    return NULL;
}
bool task_pause(unsigned pid,bool paused) {
    Task *p=task_lookup(pid);
    if (!p) return false;
    p->paused=paused;
    logf("%s pid=%u\n",paused?"PAUSE":"RESUME",pid);
    if (p->window.pixels) repaint_app(sketch_owns(p)?NOTES:STAGE);
    return true;
}
bool kill_task(unsigned pid) {
    Task *p=task_lookup(pid);
    if (!p) return false;
    logf("KILL pid=%u\n",pid);
    destroy(p);
    return true;
}
static void syscall(Task *p) {
    Frame *f=&p->frame;
    p->syscalls++;
    uint64_t arg=f->rdi,n=f->rsi;
    if (p->filter && (f->rax==N_WINDOW || f->rax==N_SCORE || f->rax==N_FRAME)) {
        f->rax=-1;
        return;
    }
    switch (f->rax) {
    case N_SEND: case N_RECV: case N_PEER:channel_io(p);return;
    case N_CHIME:f->rax=stage_chime(p,arg);return;
    case N_PHRASE:f->rax=stage_phrase(p,arg);return;
    case N_INKS:f->rax=stage_inks(p,arg);return;
    case N_OFFER:f->rax=offer_capture(p,arg,n);return;
    case N_WAIT_INPUT:
        p->window.waiting=p->window.pixels!=NULL;
        f->rax=p->window.waiting;
        return;
    case N_DOCUMENT: case N_OUTPUT:
        if (f->rax==N_DOCUMENT && sketch_owns(p)) sketch_filter_hint(p);
        filter_io(p);
        return;
    case N_EXIT:
        report_exit(p,(unsigned)arg);
        destroy(p);
        return;
    case N_WRITE: {
        char buf[192];
        if (n>=sizeof(buf) || !user_copy(p,buf,arg,n,false)) {f->rax=-1;return;}
        buf[n]=0;
        console(buf);
        f->rax=n;
        return;
    }
    case N_RESULT: case N_SIGNED:
        if (sketch_owns(p)) sketch_result(p,(unsigned)arg,f->rax==N_SIGNED);
        else print(f->rax==N_SIGNED?"result = %d":"result = %u",(unsigned)arg);
        f->rax=0;
        return;
    case N_DIAG: case N_INPUT: case N_MODULE: case N_PUBLISH: build_io(p);return;
    case N_WINDOW:
        f->rax=stage_attach(p)?sketch_prepare(p):UINT64_MAX;
        return;
    case N_PRESENT: {
        static uint8_t pixels[VIEW_BYTES];
        f->rax=-1;
        if (p->window.pixels && n==VIEW_BYTES && user_copy(p,pixels,arg,n,false)) stage_swap(p,pixels);
        return;
    }
    case N_SCORE: {
        uint8_t notes[SCORE_STEPS];
        f->rax=-1;
        if (n!=SCORE_STEPS || !user_copy(p,notes,arg,sizeof(notes),false)) return;
        if (sketch_owns(p)) sketch_score(p,notes,(unsigned)f->rdx);
        else if (!music_receive(notes,(unsigned)f->rdx,p->name)) return;
        f->rax=0;
        return;
    }
    case N_FRAME: {
        static uint8_t pixels[FRAME_SIZE];
        if (n!=FRAME_SIZE || !user_copy(p,pixels,arg,n,false)) {f->rax=-1;return;}
        if (sketch_owns(p)) {f->rax=sketch_frame(p,pixels)?0:-1;return;}
        echo_frame(pixels);
        f->rax=0;
        return;
    }
    case N_SLEEP:
        if (arg>86400*HZ) {f->rax=-1;return;}
        p->state=SLEEPING;
        p->wake=ticks+arg;
        f->rax=0;
        return;
    case N_TICKS: f->rax=ticks;return;
    case N_YIELD: f->rax=0;return;
    case N_PID: f->rax=p->pid;return;
    default: f->rax=-1;
    }
}
/* Kernel runs on a private stack with interrupts masked at each handoff. */
bool schedule(void) {
    for (unsigned i=0;i<TASK_LIMIT;i++) {
        Task *p=&tasks[cursor];
        cursor=(cursor+1)%TASK_LIMIT;
        if (p->paused) continue;
        if (p->state==SLEEPING && ticks>=p->wake) p->state=RUNNING;
        if (p->state==WAITING && stage_wake(p)) p->state=RUNNING;
        if (p->state!=RUNNING) continue;
        switches++;p->slices++;
        uint64_t begin=cycles();
        p->frame=*arch_run(&p->frame,(uintptr_t)p->image.root);
        uint64_t elapsed=cycles()-begin;
        user_cycles+=elapsed;
        p->elapsed+=elapsed;
        if (p->frame.vector==TIMER) {
            timer_ack();
            p->preempts++;
        } else if (p->frame.vector==SYSCALL) syscall(p);
        else {
            char line[96];
            fmt(line,sizeof(line),"fault %u in %s #%u at %08x",(uint32_t)p->frame.vector,
                p->name,p->pid,(unsigned)p->frame.ip);
            console(line);
            destroy(p);
        }
        return true;
    }
    return false;
}
