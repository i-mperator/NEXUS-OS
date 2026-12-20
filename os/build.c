#include "channel.h"
#include "stage.h"
#include "offer.h"
#include "build.h"
#include "ambient.h"
#include "elf.h"
#include "filter.h"
#include "sketch.h"
#include "document.h"
#include "ui.h"
#include "fs.h"

/* There is at most one grant per compiler task. A program launched by
 * name (including nexc itself) doesn't acquire its slot's previous grant. */
typedef enum {INSTALL,EXAMPLE,TRANSIENT,DRAFT} Mode;
enum {ROM_INDEX=-1,TAB_INDEX=-2};
typedef struct {
    File file;
    int index;                    /* Home index, ROM_INDEX or TAB_INDEX */
    unsigned mark;                /* import in the root document */
} Dependency;
_Static_assert(MODULE_BYTES==FILE_SIZE,"source size differs from Home");
typedef struct Compilation {
    Mode mode;
    const Resource *source;
    File input,target;
    Dependency links[MODULE_LIMIT];
    unsigned imports;
    int index;
    unsigned arg;
    bool autorun,received,editor;
    char output[NAME_SIZE];
} Compilation;
static Compilation jobs[TASK_LIMIT];

static int compile(const Compilation *job,const char *draft) {
    int pid=spawn("nexc",0);
    if (pid<0) {console("build: cannot start compiler");return -1;}
    Task *p=task_lookup(pid);
    p->build=&jobs[p-tasks];
    *p->build=*job;
    if (job->mode==DRAFT && !image_source(p,0,draft,job->input.size)) {
        kill_task(pid);
        return -1;
    }
    return pid;
}
int build_demo(const Resource *source,unsigned arg) {
    if (!source || source->kind!=ROM_SOURCE || source->size>FILE_SIZE) return -1;
    Compilation job={.mode=EXAMPLE,.source=source,.arg=arg};
    copystr(job.output,NAME_SIZE,source->name);
    return compile(&job,NULL);
}
int build_transient(const char *file,unsigned arg) {
    int index=fs_find(file);
    if (index<0) return -1;
    Compilation job={.mode=TRANSIENT,.index=index,.input=*fs_info(index),.arg=arg};
    copystr(job.output,NAME_SIZE,file);
    return compile(&job,NULL);
}
int build_draft(const char *file,const char *data,unsigned len,unsigned arg) {
    if (len>FILE_SIZE) return -1;
    Compilation job={.mode=DRAFT,.input.size=len,.arg=arg};
    copystr(job.output,NAME_SIZE,file);
    return compile(&job,data);
}
void build_release(Task *p) {
    p->build=NULL;
}
static bool generated(int idx) {
    if (fs_info(idx)->size<sizeof(Elf)) return false;
    const uint8_t *d=fs_data(idx),mark[]={127,'E','L','F',2,1,1,'N'};
    for (unsigned i=0;i<sizeof(mark);i++) if (d[i]!=mark[i]) return false;
    return validate_elf(d,fs_info(idx)->size);
}
static int build_disk(const char *file,bool autorun,unsigned arg,bool editor) {
    int index=fs_find(file);
    if (index<0) {console("build: source not found");return -1;}
    Compilation job={.mode=INSTALL,.index=index,.input=*fs_info(index),.arg=arg,.autorun=autorun,.editor=editor};
    unsigned n=strlen(file);
    if (n>=4 && (same(file+n-4,".nex") || same(file+n-4,".txt"))) n-=4;
    if (!n || n+5>sizeof(job.output)) {console("build: choose a shorter name");return -1;}
    memcpy(job.output,file,n);
    copystr(job.output+n,5,".elf");
    int dest=fs_find(job.output);
    if (dest>=0) {
        if (!generated(dest)) {console("build: destination in use");return -1;}
        job.target=*fs_info(dest);
    }
    return compile(&job,NULL);
}
int build_source(const char *file,bool autorun,unsigned arg) {return build_disk(file,autorun,arg,false);}
int build_document(const char *file,unsigned arg) {return build_disk(file,true,arg,true);}

static bool unchanged(const File *expected,int index) {
    const File *file=fs_info(index);
    if (!expected->name[0]) return !file;
    return file && file->revision==expected->revision && file->size==expected->size &&
        file->sum==expected->sum && same(file->name,expected->name);
}
static bool map_source(Task *p,unsigned slot,const Resource *r,int index) {
    if (!r) return image_source(p,slot,fs_data(index),fs_info(index)->size);
    void *data=rom_open(r);
    bool ok=image_source(p,slot,data,r->size);
    rom_drop(r,data);
    return ok;
}
static void read_source(Task *p,Compilation *b) {
    if (b->received) return;
    Frame *f=&p->frame;
    const Resource *r=b->source;
    unsigned size=r?r->size:b->input.size;
    if (f->rsi<size || f->rdi!=MODULE_BASE) return;
    if (b->mode==DRAFT || map_source(p,0,r,b->index)) {
        b->received=true;
        f->rax=size;
    }
}
/* The compiler passes a reference into an already mapped source, never
 * a mutable path. Library dependencies cannot fall back to Home. */
static void read_module(Task *p,Compilation *b) {
    Frame *f=&p->frame;
    if (b->imports==MODULE_LIMIT || f->rdx!=b->imports+1 ||
        f->rdi<MODULE_BASE || f->rdi>=MODULE_BASE+(b->imports+1)*MODULE_STRIDE ||
        f->rsi<5 || f->rsi>=FILE_NAME) return;
    unsigned slot=(f->rdi-MODULE_BASE)/MODULE_STRIDE,off=(f->rdi-MODULE_BASE)%MODULE_STRIDE;
    Dependency *parent=slot?b->links+slot-1:NULL;
    unsigned length=parent?parent->file.size:b->source?b->source->size:b->input.size;
    unsigned n=f->rsi;
    char quoted[FILE_NAME+1],*name=quoted+1;
    if (!off || off+n>=length || !user_copy(p,quoted,f->rdi-1,n+2,false) ||
        quoted[0]!='"' || name[n]!='"') return;
    name[n]=0;
    bool library=*name=='@';
    if (strlen(name)!=n || !fs_name_valid(name+library) || !same(name+n-4,".nex")) return;
    if (!library && (b->mode==EXAMPLE || (b->mode==DRAFT && *b->output=='@') ||
                     (parent && parent->index==ROM_INDEX))) {
        f->rax=UINT64_MAX-2;
        return;
    }
    if (same(name,b->mode==INSTALL || b->mode==TRANSIENT?b->input.name:b->output)) {
        f->rax=UINT64_MAX-1;
        return;
    }
    for (unsigned i=0;i<b->imports;i++) if (same(b->links[i].file.name,name)) return;
    Dependency link={.mark=parent?parent->mark:off,.index=ROM_INDEX};
    const Resource *r=NULL;
    const uint8_t *draft=NULL;
    if (library) {
        r=rom_find(ROM_LIBRARY,name+1);
        if (!r) return;
        copystr(link.file.name,FILE_NAME,name);
        link.file.size=r->size;
        link.file.sum=r->checksum;
    } else if ((b->mode==DRAFT || b->editor) && (draft=document_draft(name,&link.file))) {
        if (b->editor) {f->rax=UINT64_MAX-3;return;}
        link.index=TAB_INDEX;
    } else {
        link.index=fs_find(name);
        if (link.index<0) return;
        link.file=*fs_info(link.index);
    }
    if (draft) {
        if (!image_source(p,b->imports+1,draft,link.file.size)) return;
    } else if (!map_source(p,b->imports+1,r,link.index)) return;
    b->links[b->imports++]=link;
    f->rax=link.file.size;
    logf("MODULE pid=%u slot=%u name=%s rev=%u bytes=%u frames=%u\n",p->pid,b->imports,
         name,link.file.revision,link.file.size,p->frames);
}
static void diagnostic(Task *p,Compilation *b) {
    Frame *f=&p->frame;
    char message[96];
    unsigned slot=f->rdx>>32,at=(unsigned)f->rdx;
    if ((b->mode!=INSTALL && b->mode!=DRAFT) || slot>b->imports || !f->rsi || f->rsi>=sizeof(message) ||
        !user_copy(p,message,f->rdi,f->rsi,false)) return;
    message[f->rsi]=0;
    BuildError error={.message=message,.offset=at};
    if (slot) {
        Dependency *d=b->links+slot-1;
        if (at>d->file.size) return;
        error.offset=d->mark;
        error.file=&d->file;
        error.at=at;
        error.line=error.column=1;
        uint8_t bytes[128];
        for (unsigned i=0;i<at;i+=sizeof(bytes)) {
            unsigned n=min(sizeof(bytes),at-i);
            if (!user_copy(p,bytes,MODULE_BASE+slot*MODULE_STRIDE+i,n,false)) return;
            for (unsigned j=0;j<n;j++)
                if (bytes[j]=='\n') {error.line++;error.column=1;}
                else if ((bytes[j]&0xc0)!=0x80) error.column++;
        }
    }
    if (error.offset>b->input.size) return;
    if (b->mode==DRAFT) sketch_diagnostic(p->pid,&error);
    else notes_diagnostic(p->pid,b->index,&error);
    f->rax=0;
}
/* The old task is a private copy. Move only the resources requested by
 * this launch before the compiler's mappings and build grant are freed. */
void build_handoff(Task *compiler,Task *child,const uint8_t *elf,unsigned n) {
    Compilation *b=compiler->build;
    child->origin=b->source;
    offer_handoff(compiler,child);
    if (b->mode==INSTALL) return;
    if (b->mode==DRAFT) {sketch_handoff(compiler->pid,child->pid);return;}
    channel_handoff(compiler,child);
    stage_handoff(compiler,child);
    filter_handoff(compiler,child,elf,n);
    ambient_handoff(compiler,child);
    if (!child->filter || !child->origin)
        print("%s %s  pid %u",child->filter?"filter":child->channel.peer?"pair":"demo",b->output,child->pid);
}
static void publish(Task *p,Compilation *b) {
    Frame *f=&p->frame;
    static uint8_t binary[FILE_SIZE];
    uint64_t n=f->rsi;
    if (n>FILE_SIZE || n<sizeof(Elf) || !user_copy(p,binary,f->rdi,n,false)) return;
    if (b->mode==INSTALL && !unchanged(&b->target,fs_find(b->output))) {
        console("build: destination changed");
        return;
    }
    Image image;
    if (!image_load(&image,binary,n)) {console("build: cannot load result");return;}
    if (b->mode==INSTALL) {
        const char *error=fs_write(b->output,binary,n);
        if (error) {console(error);image_release(&image);return;}
        print("built %s (%u bytes)",b->output,(unsigned)n);
        f->rax=0;
        if (!b->autorun) {image_release(&image);return;}
    }
    task_replace_compiler(p,image,b->output,b->arg,binary,n);
}
static bool dependency_current(const Compilation *b,const Dependency *d) {
    if (d->index==ROM_INDEX) return true;
    File tab;
    if ((b->editor || b->mode==DRAFT) && document_draft(d->file.name,&tab))
        return d->index==TAB_INDEX && d->file.size==tab.size && d->file.sum==tab.sum;
    return d->index>=0 && unchanged(&d->file,d->index);
}
void build_io(Task *p) {
    Compilation *b=p->build;
    unsigned op=p->frame.rax;
    p->frame.rax=-1;
    if (!b) return;
    if ((b->mode==INSTALL || b->mode==TRANSIENT) && !unchanged(&b->input,b->index)) {
        build_release(p);
        console("build: source changed");
        return;
    }
    if (op==N_INPUT) {read_source(p,b);return;}
    if (!b->received) return;
    for (unsigned i=0;i<b->imports;i++) {
        Dependency *d=b->links+i;
        if (!dependency_current(b,d)) {
            build_release(p);
            console("build: module changed");
            return;
        }
    }
    if (op==N_MODULE) {read_module(p,b);return;}
    if (op==N_DIAG) diagnostic(p,b);
    else if (op==N_PUBLISH) publish(p,b);
    if (p->build) build_release(p);
}
