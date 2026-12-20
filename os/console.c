#include "channel.h"
#include "stage.h"
#include "filter.h"
#include "ui.h"
#include "rom.h"
#include "music.h"
#include "desktop.h"
#include "fs.h"
#include "console.h"
#include "build.h"
#include "card.h"

Terminal terminal;
enum {HISTORY=16};
static char history[HISTORY][LINE+1],unfinished[LINE+1];
static unsigned entered,back;
static bool from_serial;
static const char *prompt="nx> ";

static void push_line(const char *s,size_t n) {
    char *dst=terminal.text[terminal.count++%LINES];
    memcpy(dst,s,n);
    dst[n]=0;
    terminal.revision++;
}
void console(const char *s) {
    size_t i=0;
    logf("%s\n",s);
    for (;;) {
        if (s[i]=='\n' || !s[i] || i==LINE) {
            push_line(s,i);
            if (!s[i]) break;
            s+=i;
            if (*s=='\n') s++;
            i=0;
        } else i++;
    }
}
void console_bytes(const uint8_t *data,unsigned n) {
    unsigned k=0;
    char line[LINE+1];
    for (unsigned j=0;j<n;j++) {
        if (j && !(j%256)) audio_service();
        if (k>LINE-4 && (data[j]&0xc0)==0xc0) {line[k]=0;console(line);k=0;}
        if (data[j]!='\n') line[k++]=data[j]>=32 && data[j]!=127?data[j]:'.';
        if (k==LINE || data[j]=='\n' || j+1==n) {line[k]=0;console(line);k=0;}
    }
}
bool next_word(const char **s,char *dst,unsigned capacity) {
    const char *p=*s;
    while (*p==' ') p++;
    unsigned n=0;
    while (*p && *p!=' ') {
        if (n+1>=capacity) return false;
        dst[n++]=*p++;
    }
    dst[n]=0;
    while (*p==' ') p++;
    *s=p;
    return n!=0;
}
void power_down(void) {
    logf("POWER OFF\n");
    out16(0x604,0x2000);
    out16(0xb004,0x2000);
    for (;;) idle();
}
void reboot(void) {
    logf("REBOOT\n");
    out8(0x64,0xfe);
}
static void help(void) {
    console("help   clear   history   uptime   mem   ps [PID]   apps   kill PID");
    console("pause PID   resume PID     pair LEFT RIGHT [x [y]]");
    console("run NAME [number]    echo TEXT    reboot    off");
    console("ls   cat NAME   write NAME TEXT   mv OLD NEW   rm NAME   undo");
    console("snapshots   snapshot NAME   restore SLOT   forget SLOT");
    console("build FILE [argument]   run FILE.elf [argument]");
    console("filter PROGRAM INPUT [OUTPUT [number]]   filter list");
    console("calc EXPRESSION    e.g. calc 0xff + 3*(8-2)");
    console("scene   canvas status     run flock");
    console("demo [name] [argument]   built-in examples");
    console("card [name.nxv]   open a musical postcard");
    console("music [on|off|0..100|list|now|use NAME|album|next|prev]   gfxbench");
    console("Try: run fib 30    run ticker 5    run stress 20");
}
void command(const char *s) {
    char cmd[LINE+1],name[NAME_SIZE];
    unsigned arg=0;
    if (!next_word(&s,cmd,sizeof(cmd))) return;
    if (same(cmd,"help")) help();
    else if (same(cmd,"card")) {
        if (!*s) s=CARD_HOME;
        if (!card_key(s)) console("usage: card [name.nxv]");
        else if (!card_open(s)) console("cannot open postcard");
    }
    else if (same(cmd,"pair")) channel_command(s);
    else if (same(cmd,"filter")) filter_command(s);
    else if (same(cmd,"calc")) {
        if (!*s) {console("usage: calc EXPRESSION");return;}
        const char *err=filter_calculate(NULL,s);
        if (err) print("calc: %s",err);
    }
    else if (same(cmd,"scene")) stage_status();
    else if (same(cmd,"demo")) library_demo(s);
    else if (same(cmd,"gfxbench")) gfx_bench();
    else if (same(cmd,"echo")) console(s);
    else if (same(cmd,"clear")) {
        terminal.count=0;
        terminal.revision++;
    } else if (same(cmd,"uptime")) {
        uint64_t now=ticks;
        print("uptime %U.%02u s   ticks %U   dispatches %U",now/HZ,(unsigned)(now%HZ),now,switches);
    } else if (same(cmd,"mem")) {
        print("free %u / %u pages   %u KiB used",mem_free(),mem_total(),(mem_total()-mem_free())*4);
    } else if (same(cmd,"ps")) {
        Task *selected=NULL;
        if (*s) {
            if (!decimal(s,&arg)) {console("usage: ps [PID]");return;}
            selected=task_lookup(arg);
            if (!selected) {console("no such task");return;}
        } else print("%u active   %U dispatches",active_tasks,switches);
        for (unsigned i=0;i<TASK_LIMIT;i++) {
            Task *p=&tasks[i];
            if (!p->state || (selected && p!=selected)) continue;
            print("#%u %s  %s  %u KiB  %u slices",p->pid,p->name,
                p->paused?"paused":p->state==RUNNING?"ready":p->state==WAITING?"window":
                p->state==SENDING?"send":p->state==RECEIVING?"recv":p->state==CONNECTING?"link":"sleep",
                p->frames*4,p->slices);
            if (selected) print("task %u  calls=%u preempt=%u frames=%u tsc=%U",
                                p->pid,p->syscalls,p->preempts,p->window.sequence,p->elapsed);
            if (selected && (p->channel.peer || p->channel.sent || p->channel.received))
                print("peer=%u sent=%u received=%u",p->channel.peer?p->channel.peer->pid:0,
                      p->channel.sent,p->channel.received);
        }
    } else if (same(cmd,"apps")) {
        for (const Resource *r=resources;r->name;r++) if (r->kind==ROM_PROGRAM)
            print("%s  ELF64  %u bytes",r->name,r->size);
    } else if (same(cmd,"build")) {
        if (!next_word(&s,name,sizeof(name)) || (*s && !parse_argument(s,&arg))) console("usage: build FILE [argument]");
        else build_source(name,*s!=0,arg);
    } else if (same(cmd,"run")) {
        if (!next_word(&s,name,sizeof(name)) || (*s && !parse_argument(s,&arg))) {
            console("usage: run NAME [number]");return;
        }
        int pid=spawn(name,arg);
        if (pid>0) print("started #%u %s",(unsigned)pid,name);
        else console(pid==-1?"unknown program":pid==-2?"cannot load ELF":"task table full");
    } else if (same(cmd,"pause") || same(cmd,"resume")) {
        bool paused=same(cmd,"pause");
        if (!decimal(s,&arg) || !task_pause(arg,paused)) console("no such task");
        else print("%s #%u",paused?"paused":"resumed",arg);
    } else if (same(cmd,"kill")) {
        if (!decimal(s,&arg) || !kill_task(arg)) console("no such task");
        else print("stopped #%u",arg);
    } else if (same(cmd,"history")) {
        unsigned n=entered>HISTORY?HISTORY:entered;
        while (n) {console(history[(entered-n)%HISTORY]);n--;}
    } else if (same(cmd,"reboot")) reboot();
    else if (same(cmd,"off")) power_down();
    else if (!music_command(cmd,s) && !fs_command(cmd,s)) print("unknown command: %s",cmd);
}
void terminal_key(int key) {
    Terminal *t=&terminal;
    t->revision++;
    if (key==KEY_PGUP) {t->offset=min(t->offset+8,min(t->count,LINES));return;}
    if (key==KEY_PGDN) {t->offset=max(0,(int)t->offset-8);return;}
    t->offset=0;
    if (key=='\r' || key=='\n') {
        char buf[LINE+8];
        if (from_serial) logf("\n");
        fmt(buf,sizeof(buf),"%s%s",prompt,t->input);
        push_line(buf,min(strlen(buf),LINE));
        if (t->length) {
            copystr(history[entered++%HISTORY],LINE+1,t->input);
            command(t->input);
        }
        t->cursor=t->length=back=0;
        t->input[0]=0;
        logf("%s",prompt);
        return;
    }
    if (key==KEY_UP || key==KEY_DOWN) {
        if (!back) copystr(unfinished,sizeof(unfinished),t->input);
        if (key==KEY_UP && back<HISTORY && back<entered) back++;
        if (key==KEY_DOWN && back) back--;
        copystr(t->input,sizeof(t->input),back?history[(entered-back)%HISTORY]:unfinished);
        t->cursor=t->length=strlen(t->input);
    } else if (key==KEY_LEFT && t->cursor) t->cursor--;
    else if (key==KEY_RIGHT && t->cursor<t->length) t->cursor++;
    else if (key==KEY_HOME) t->cursor=0;
    else if (key==KEY_END) t->cursor=t->length;
    else if (key==3 || key==27) {t->cursor=t->length=back=0;t->input[0]=0;}
    else if (key==12) t->count=0;
    else if (key==8 || key==127 || key==KEY_DEL) {
        if (key!=KEY_DEL) {if (!t->cursor) return; t->cursor--;}
        if (t->cursor<t->length) {
            memmove(t->input+t->cursor,t->input+t->cursor+1,t->length-t->cursor);
            t->length--;
        }
    } else if (key>=32 && key<=126 && t->length<LINE) {
        memmove(t->input+t->cursor+1,t->input+t->cursor,t->length-t->cursor+1);
        t->input[t->cursor++]=key;
        t->length++;
        if (from_serial && t->cursor==t->length) {logf("%c",key);return;}
    }
    if (from_serial) {
        logf("\r%s%s\033[K",prompt,t->input);
        if (t->cursor<t->length) logf("\033[%uD",t->length-t->cursor);
    }
}
void terminal_poll(void) {
    static int esc=0,prev;
    from_serial=true;
    for (unsigned count=0;count<64;count++) {
        int c=serial_read();
        if (c<0) break;
        if (c==27) {esc=1;continue;}
        if (esc==1 && c=='[') {esc=2;continue;}
        if (esc==2 && c>='A' && c<='D') {
            static const int arrows[]={KEY_UP,KEY_DOWN,KEY_RIGHT,KEY_LEFT};
            c=arrows[c-'A'];
        }
        esc=0;
        if (!(c=='\n' && prev=='\r')) terminal_key(c);
        prev=c;
    }
    from_serial=false;
}
void console_init(void) {
    console("NEXUS / 0.3   x86-64");
    console("Type help for commands.");
    logf("READY\n%s",prompt);
}
