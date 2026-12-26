#include "build.h"
#include "filter.h"
#include "histogram.h"
#include "document.h"

_Static_assert(FILE_SIZE==DOCUMENT_SIZE,"Home and document ABI");
enum Destination {TERMINAL,COUNTS,CREATE,REPORT,EDIT,PREVIEW};
typedef struct FilterJob {
    enum Destination dest;
    FilterPreview *preview;
    unsigned length,revision;
    bool worker,received,finished;
    char name[FILE_NAME];
    uint8_t input[DOCUMENT_SIZE];
} FilterJob;
enum { JOB_PAGES=(sizeof(FilterJob)+PAGE-1)/PAGE };

/* Reuse code only. Never cache a Home build, arguments, grants, or a
 * running address space. The read-only resource index is the cache key. */
static struct {
    const Resource *source;
    unsigned len;
    uint8_t bytes[FILE_SIZE];
} cache;

static bool equal_data(const void *a,const void *b,unsigned n) {
    const uint8_t *x=a,*y=b;
    for (unsigned i=0;i<n;i++) if (x[i]!=y[i]) return false;
    return true;
}
static bool extension(const char *name,const char *suffix) {
    unsigned n=strlen(name);
    return n>4 && same(name+n-4,suffix);
}
static void deliver(FilterJob *job,const uint8_t *data,unsigned n) {
    FilterPreview *view=job->preview;
    job->preview=NULL;
    view->pid=0;
    view->receive(data,n);
}
void filter_release(Task *p) {
    if (!p->filter) return;
    if (p->filter->preview) deliver(p->filter,NULL,0);
    release(p->filter,JOB_PAGES);
    p->frames-=JOB_PAGES;
    p->filter=NULL;
}
static void attach(Task *p,FilterJob *job) {
    if (job->preview) job->preview->pid=p->pid;
    p->filter=job;
    p->frames+=JOB_PAGES;
}
void filter_handoff(Task *compiler,Task *child,const uint8_t *elf,unsigned n) {
    FilterJob *job=compiler->filter;
    if (!job) return;
    if (child->origin && n<=sizeof(cache.bytes)) {
        cache.source=child->origin;
        cache.len=n;
        memcpy(cache.bytes,elf,n);
    }
    compiler->filter=NULL;
    compiler->frames-=JOB_PAGES;
    job->worker=true;
    attach(child,job);
}
static const char *launch(const char *program,const void *data,unsigned len,
                          enum Destination dest,const char *name,unsigned arg,FilterPreview *preview) {
    if (len>DOCUMENT_SIZE) return "input too large";
    if (dest==CREATE) {
        if (!fs_name_valid(name)) return "invalid destination";
        if (fs_find(name)>=0) return "destination in use";
        if (fs_mode()==FS_READONLY) return "read-only";
    }
    const Resource *source=NULL;
    bool executable=extension(program,".elf");
    if (same(program,"stats") || same(program,"tidy") || same(program,"caps") ||
        same(program,"calc") || same(program,"histogram")) {
        char file[NAME_SIZE];
        fmt(file,sizeof(file),"%s.nex",program);
        source=rom_find(ROM_SOURCE,file);
        if (!source) return "built-in unavailable";
    } else if ((!executable && !extension(program,".nex")) || fs_find(program)<0)
        return "expected stats, tidy, caps, calc, histogram, a .nex source or an .elf";
    FilterJob *job=pages(JOB_PAGES);
    if (!job) return "out of memory";
    job->dest=dest;
    job->preview=preview;
    job->length=len;
    job->revision=note.revision;
    bool reuse=source && source==cache.source;
    job->worker=executable || reuse;
    copystr(job->name,sizeof(job->name),name);
    memcpy(job->input,data,len);
    int pid;
    if (reuse) pid=spawn_elf(source->name,cache.bytes,cache.len,arg);
    else if (source) pid=build_demo(source,arg);
    else pid=executable?spawn(program,arg):build_transient(program,arg);
    if (pid<0) {
        release(job,JOB_PAGES);
        return "cannot start filter";
    }
    Task *p=task_lookup(pid);
    if (reuse) {
        p->origin=source;
        logf("FILTER cached=%u name=%s\n",p->pid,source->name);
    }
    attach(p,job);
    logf("FILTER start=%u name=%s bytes=%u\n",(unsigned)pid,program,len);
    return NULL;
}
const char *filter_preview(FilterPreview *target,const char *program,int index,unsigned arg) {
    const File *in=fs_info(index);
    if (!in || target->pid) return "input unavailable";
    return launch(program,fs_data(index),in->size,PREVIEW,in->name,arg,target);
}
const char *filter_calculate(FilterPreview *target,const char *expression) {
    if (target && target->pid) return "already running";
    return launch("calc",expression,strlen(expression),target?PREVIEW:TERMINAL,"",0,target);
}
void filter_command(const char *s) {
    if (!*s || same(s,"list")) {
        console("filter PROGRAM INPUT [OUTPUT [number]]");
        console("PROGRAM: stats, tidy, caps, calc, histogram, file.nex or file.elf");
        console("Use '-' for a terminal preview. Output must be a new name.");
        return;
    }
    char program[NAME_SIZE],input[FILE_NAME],output[FILE_NAME]="-";
    unsigned arg=0;
    if (!next_word(&s,program,sizeof(program)) || !next_word(&s,input,sizeof(input)) ||
        (*s && !next_word(&s,output,sizeof(output))) || (*s && !decimal(s,&arg))) {
        console("usage: filter PROGRAM INPUT [OUTPUT [number]]");
        return;
    }
    int index=fs_find(input);
    if (index<0) {console("filter: no such input");return;}
    enum Destination dest=CREATE;
    if (same(output,"-")) dest=same(program,"histogram")?COUNTS:TERMINAL;
    const char *err=launch(program,fs_data(index),fs_info(index)->size,dest,output,arg,NULL);
    if (err) print("filter: %s",err);
}
void filter_note(bool report) {
    const char *err=launch(report?"stats":"tidy",note.data,note.len,report?REPORT:EDIT,note.name,0,NULL);
    if (err) popup("Не удалось запустить обработку текста");
}
/* Preserve both ends of a selection across removal of trailing blanks.
 * Map by line and byte column. CRLF counts as one newline. */
static unsigned map_offset(unsigned at,const char *text,unsigned n) {
    unsigned i=0,line=0,out=0;
    while (i<at) {
        char c=note.data[i++];
        if (c!='\r' && c!='\n') continue;
        if (c=='\r' && i<at && note.data[i]=='\n') i++;
        line=i;
        while (out<n && text[out]!='\n') out++;
        if (out<n) out++;
    }
    unsigned col=at-line;
    while (col && out<n && text[out]!='\n') {out++;col--;}
    return out;
}
static const char *apply(FilterJob *job,const char *text,unsigned n) {
    if (job->dest==CREATE) {
        if (fs_find(job->name)>=0) return "destination in use";
        const char *err=fs_write(job->name,text,n);
        if (err) return err;
        print("filter saved %s (%u bytes)",job->name,n);
    } else if (job->dest==PREVIEW) {
        deliver(job,(const uint8_t *)text,n);
    } else if (job->dest==COUNTS) {
        if (n!=HISTOGRAM_BYTES) return "invalid histogram";
        Histogram h=histogram_summary(text);
        print("histogram distinct=%u peak=%u count=%u",h.distinct,h.peak,h.count);
    } else if (job->dest==TERMINAL) {
        console_bytes((const uint8_t *)text,n);
    } else {
        if (note.len!=job->length || note.revision!=job->revision || !same(note.name,job->name) ||
            !equal_data(note.data,job->input,note.len)) {
            popup("Документ изменился. Повтори команду");
            return "document changed";
        }
        if (strlen(text)!=n) return "binary output in editor";
        if (job->dest==REPORT) {
            popup(text);
            print("%s",text);
        } else if (n==note.len && equal_data(note.data,text,n)) popup("Лишних пробелов нет");
        else {
            unsigned anchor=map_offset(note.anchor,text,n),cursor=map_offset(note.cur,text,n);
            if (!document_replace(0,note.len,text,n)) return "editor refused result";
            document_select(anchor,cursor);
            popup("Текст очищен. Ctrl+Z отменит правку");
        }
    }
    return NULL;
}
void filter_io(Task *p) {
    FilterJob *job=p->filter;
    Frame *f=&p->frame;
    bool input=f->rax==N_DOCUMENT;
    f->rax=-1;
    if (!job || !job->worker || job->finished) return;
    if (input) {
        if (job->received || f->rsi<job->length ||
            !user_copy(p,job->input,f->rdi,job->length,true)) return;
        job->received=true;
        f->rax=job->length;
        return;
    }
    if (!job->received) return;
    job->finished=true;
    // The syscall runs to completion on the single kernel stack.
    static char output[DOCUMENT_SIZE+1];
    if (f->rsi>DOCUMENT_SIZE) {console("filter: output too large");return;}
    unsigned n=f->rsi;
    if (!user_copy(p,output,f->rdi,n,false)) return;
    output[n]=0;
    const char *err=apply(job,output,n);
    if (err) {print("filter: %s",err);return;}
    logf("FILTER done=%u bytes=%u\n",p->pid,n);
    f->rax=0;
}
