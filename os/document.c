#include "document.h"
#include "sketch.h"

Document note;

/* Redo is the unused tail of this bounded sequence. A replacement, even a
 * paste over the entire document, is one undo step. Only changed bytes live
 * here, so single keystrokes need no 8 KiB copies. */
typedef struct {unsigned offset,start,old,len,from,anchor,after,after_anchor;} Edit;
static struct {
    Edit items[256];
    char bytes[4*FILE_SIZE];
    unsigned count,at,used;
} edits;
static char saved[FILE_SIZE+1];
void document_saved(void) {
    memcpy(saved,note.data,note.len+1);
    note.modified=false;
}
void document_reset(void) {
    note.version++;
    sketch_close();
    note.argument=10;
    notes_clear_diagnostic();
    find_close();
    edits.count=edits.at=edits.used=0;
    note.anchor=note.cur;
    document_saved();
}
static void apply(unsigned start,unsigned old,const char *s,unsigned size) {
    notes_clear_diagnostic();
    note.version++;
    memmove(note.data+start+size,note.data+start+old,note.len-start-old+1);
    memcpy(note.data+start,s,size);
    note.len=note.len-old+size;
    note.cur=note.anchor=start+size;
    note.modified=!same(saved,note.data);
    notes_reflow();
    sketch_changed();
}
bool document_replace(unsigned start,unsigned stop,const char *s,unsigned size) {
    if (*note.name=='@') {
        popup("Библиотека NEX   Ctrl+Shift+S   Создать копию");
        return false;
    }
    unsigned old=stop-start,bytes=old+size;
    if (!bytes) return false;
    if (note.len-old+size>FILE_SIZE) {popup("Файл заполнен");return false;}
    if (edits.at<edits.count) {
        edits.used=edits.items[edits.at].offset;
        edits.count=edits.at;
    }
    while (edits.count>=COUNT(edits.items) || edits.used+bytes>sizeof(edits.bytes)) {
        unsigned n=edits.items[0].old+edits.items[0].len;
        edits.used-=n;
        memmove(edits.bytes,edits.bytes+n,edits.used);
        edits.count--;
        for (unsigned j=0;j<edits.count;j++) {
            edits.items[j]=edits.items[j+1];
            edits.items[j].offset-=n;
        }
    }
    Edit e={edits.used,start,old,size,note.cur,note.anchor,start+size,start+size};
    memcpy(edits.bytes+edits.used,note.data+start,old);
    memcpy(edits.bytes+edits.used+old,s,size);
    edits.items[edits.count++]=e;
    edits.used+=bytes;
    edits.at=edits.count;
    apply(start,old,s,size);
    return true;
}
void document_select(unsigned anchor,unsigned cursor) {
    if (!edits.at || anchor>note.len || cursor>note.len) return;
    Edit *e=&edits.items[edits.at-1];
    e->after=note.cur=cursor;
    e->after_anchor=note.anchor=anchor;
}
void document_history(bool redo) {
    if (redo) {
        if (edits.at==edits.count) return;
        Edit e=edits.items[edits.at++];
        apply(e.start,e.old,edits.bytes+e.offset+e.old,e.len);
        note.cur=e.after;
        note.anchor=e.after_anchor;
    } else {
        if (!edits.at) return;
        Edit e=edits.items[--edits.at];
        apply(e.start,e.len,edits.bytes+e.offset,e.old);
        note.cur=e.from;
        note.anchor=e.anchor;
    }
}

/* Inactive documents hold only the bytes in use. The line and color
 * tables are rebuilt on activation. No editor pointers survive a swap. */
typedef struct {
    char name[FILE_NAME];
    unsigned pages,len,cur,anchor,view,revision,argument;
    unsigned count,at,used,saved_bytes;
    char data[];
} Stored;
static Stored *tabs[MODULE_LIMIT+1];
static unsigned current,total=1;

unsigned tab_current(void) {return current;}
unsigned tab_count(void) {return total;}
const char *tab_name(unsigned i) {return i==current?note.name:tabs[i]->name;}
bool tab_dirty(unsigned i) {return i==current?note.modified:tabs[i]->saved_bytes!=0;}
int tab_find(const char *name) {
    for (unsigned i=0;i<total;i++) if (same(tab_name(i),name)) return i;
    return -1;
}
bool notes_dirty(void) {
    for (unsigned i=0;i<total;i++) if (tab_dirty(i)) return true;
    return false;
}
bool tab_matches(unsigned i,const File *f) {
    Stored *s=tabs[i];
    unsigned n=s?s->len:note.len,r=s?s->revision:note.revision;
    if (f->revision && (tab_dirty(i) || r!=f->revision)) return false;
    return n==f->size && crc32(s?s->data:note.data,n)==f->sum;
}
void tab_renamed(const char *old,unsigned revision,const char *name) {
    int i=tab_find(old);
    if (i<0 || (unsigned)i==current) return;
    Stored *s=tabs[i];
    if (s->revision!=revision) return;
    copystr(s->name,FILE_NAME,name);
    s->revision=fs_info(fs_find(name))->revision;
    repaint_app(NOTES);
}
/* A preview may read another unsaved tab. The build immediately copies
 * it into the compiler's address space, as it does for the root draft. */
const uint8_t *document_draft(const char *name,File *info) {
    int i=tab_find(name);
    if (i<0 || *name=='@') return NULL;
    Stored *s=tabs[i];
    if (!tab_dirty(i) && (s?s->revision:note.revision)) return NULL;
    const uint8_t *data=(const uint8_t *)(s?s->data:note.data);
    *info=(File){.size=s?s->len:note.len};
    info->sum=crc32(data,info->size);
    copystr(info->name,FILE_NAME,name);
    return data;
}
static bool store(void) {
    unsigned original=note.modified?strlen(saved)+1:0;
    unsigned bytes=sizeof(Stored)+note.len+1+original+edits.count*sizeof(Edit)+edits.used;
    unsigned count=(bytes+PAGE-1)/PAGE;
    Stored *s=pages(count);
    if (!s) {popup("Недостаточно памяти для вкладки");return false;}
    *s=(Stored){.pages=count,.len=note.len,.cur=note.cur,.anchor=note.anchor,.view=note.view,
        .revision=note.revision,.argument=note.argument,.count=edits.count,.at=edits.at,
        .used=edits.used,.saved_bytes=original};
    copystr(s->name,FILE_NAME,note.name);
    char *p=s->data;
    memcpy(p,note.data,note.len+1);
    p+=note.len+1;
    memcpy(p,saved,original);
    p+=original;
    memcpy(p,edits.items,edits.count*sizeof(Edit));
    memcpy(p+edits.count*sizeof(Edit),edits.bytes,edits.used);
    tabs[current]=s;
    logf("TAB store=%s pages=%u edits=%u dirty=%u\n",s->name,count,s->count,note.modified);
    return true;
}
static void restore(unsigned i) {
    Stored *s=tabs[i];
    current=i;
    tabs[i]=NULL;
    copystr(note.name,FILE_NAME,s->name);
    note.len=s->len;
    note.cur=s->cur;
    note.view=s->view;
    note.revision=s->revision;
    memcpy(note.data,s->data,note.len+1);
    document_reset();
    note.anchor=s->anchor;
    note.argument=s->argument;
    note.modified=s->saved_bytes!=0;
    const char *p=s->data+note.len+1;
    memcpy(saved,p,s->saved_bytes);
    p+=s->saved_bytes;
    edits.count=s->count;
    edits.at=s->at;
    edits.used=s->used;
    memcpy(edits.items,p,s->count*sizeof(Edit));
    memcpy(edits.bytes,p+s->count*sizeof(Edit),s->used);
    release(s,s->pages);
    notes_reflow();
    logf("TAB active=%s count=%u dirty=%u cursor=%u anchor=%u\n",
         note.name,total,note.modified,note.cur,note.anchor);
}
bool tab_add(void) {
    if (!*note.name) return true;
    if (total==COUNT(tabs)) {popup("Все вкладки заняты. Ctrl+W закроет текущую");return false;}
    if (!store()) return false;
    current=total++;
    return true;
}
bool tab_select(unsigned i) {
    if (i>=total) return false;
    if (i==current) return true;
    if (!store()) return false;
    restore(i);
    return true;
}
void tab_close(void) {
    if (total==1) return;
    if (note.modified) {popup("Сохрани правки или нажми Ctrl+D для отмены");return;}
    total--;
    for (unsigned i=current;i<total;i++) tabs[i]=tabs[i+1];
    tabs[total]=NULL;
    restore(current?current-1:0);
}
