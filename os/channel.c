#include "channel.h"
#include "build.h"
#include "console.h"

/* There are no user-visible handles to resolve. A link joins exactly two
 * live task slots. Detach both ends before either slot becomes reusable. */
static bool blocked(const Task *p) {
    return p->state==SENDING || p->state==RECEIVING;
}
void channel_release(Task *p) {
    Task *q=p->channel.peer;
    if (!q) return;
    p->channel.peer=q->channel.peer=NULL;
    if (p->channel.compiling || q->channel.compiling) {
        // Neither user program has been allowed to start yet.
        logf("PAIR cancelled=%u,%u\n",p->pid,q->pid);
        kill_task(q->pid);
    } else {
        logf("PAIR closed=%u,%u sent=%u,%u\n",p->pid,q->pid,p->channel.sent,q->channel.sent);
        // A waiter already has its failure result saved in RAX. The pause
        // flag is independent and survives both an exchange and a close.
        if (blocked(q)) q->state=RUNNING;
    }
}
static void connect(Task *p,Task *q) {
    p->channel.peer=q;
    q->channel.peer=p;
    if (p->channel.compiling || q->channel.compiling) {
        if (!p->channel.compiling) p->state=CONNECTING;
        if (!q->channel.compiling) q->state=CONNECTING;
        return;
    }
    p->state=q->state=RUNNING;
    logf("PAIR ready=%u,%u\n",p->pid,q->pid);
}
void channel_handoff(Task *compiler,Task *child) {
    Task *q=compiler->channel.peer;
    if (!q) return;
    compiler->channel.peer=NULL;
    compiler->channel.compiling=false;
    connect(child,q);
}
void channel_io(Task *p) {
    Task *q=p->channel.peer;
    Frame *f=&p->frame;
    unsigned op=f->rax;
    bool open=q && !p->channel.compiling && !q->channel.compiling;
    if (op==N_PEER) {f->rax=open?q->pid:0;return;}
    enum State waiting=op==N_SEND?SENDING:RECEIVING;
    f->rax=op==N_SEND?0:(uint32_t)f->rdi;
    if (!open) return;
    if (!blocked(q)) {p->state=waiting;return;}
    if (q->state==waiting) {
        // Both sides sent (or both tried to receive). Refuse both calls
        // instead of deadlocking two processes permanently.
        logf("PAIR mismatch=%u,%u\n",p->pid,q->pid);
        channel_release(p);
        return;
    }
    Task *writer=op==N_SEND?p:q,*reader=op==N_SEND?q:p;
    reader->frame.rax=(1ull<<32)|(uint32_t)writer->frame.rdi;
    writer->frame.rax=1;
    writer->channel.sent++;
    reader->channel.received++;
    q->state=RUNNING;
}
static int start(const char *name,unsigned arg) {
    unsigned n=strlen(name);
    if (*name=='@') {
        char path[NAME_SIZE];
        if (n<2 || n+4>sizeof(path)) return -1;
        fmt(path,sizeof(path),"%s.nex",name+1);
        return build_demo(rom_find(ROM_SOURCE,path),arg);
    }
    if (n>4 && same(name+n-4,".nex")) return build_transient(name,arg);
    return spawn(name,arg);
}
static void status(void) {
    unsigned count=0;
    for (unsigned i=0;i<TASK_LIMIT;i++) {
        const Task *p=tasks+i,*q=p->channel.peer;
        if (!q || p->pid>q->pid) continue;
        print("pair #%u %s  <->  #%u %s    sent %u / %u",p->pid,p->name,
              q->pid,q->name,p->channel.sent,q->channel.sent);
        count++;
    }
    if (!count) console("no channels");
}
void channel_command(const char *args) {
    if (!*args) {status();return;}
    char left[NAME_SIZE],right[NAME_SIZE],a[16];
    unsigned x=0,y=0;
    if (!next_word(&args,left,sizeof(left)) || !next_word(&args,right,sizeof(right)) ||
        (*args && (!next_word(&args,a,sizeof(a)) || !parse_argument(a,&x))) ||
        (*args && !parse_argument(args,&y))) {
        console("usage: pair LEFT RIGHT [x [y]]");
        return;
    }
    channel_pair(left,right,x,y);
}
int channel_pair(const char *left,const char *right,unsigned x,unsigned y) {
    if (TASK_LIMIT-active_tasks<2) {console("pair: task table full");return -1;}
    int first=start(left,x);
    if (first<0) {console("pair: cannot launch first program");return -1;}
    int second=start(right,y);
    if (second<0) {
        kill_task(first);
        console("pair: cannot launch second program");
        return -1;
    }
    Task *p=task_lookup(first),*q=task_lookup(second);
    p->channel.compiling=p->build!=NULL;
    q->channel.compiling=q->build!=NULL;
    print("pair #%u %s  <->  #%u %s",p->pid,left,q->pid,right);
    connect(p,q);
    return first;
}
