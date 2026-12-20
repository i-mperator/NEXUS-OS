#include "task.h"
#include "elf.h"

enum { P=1,RW=2,USER=4,STACK=512-USER_STACK_PAGES };
enum { PF_X=1,PF_W=2,PF_R=4,RX=PF_R|PF_X };
#define NX (1ull<<63)
#define PHYSICAL 0x000ffffffffff000ull
#define MAX_IMAGE_PAGES 64
void image_release(Image *p) {
    if (!p->root) return;
    for (int i=0;i<512;i++) if (p->pt[i]&P)
        release((void *)(p->pt[i]&PHYSICAL),1);
    release(p->root,4);
    *p=(Image){0};
}
static bool new_page(Image *p,unsigned index,unsigned flags) {
    if (p->pt[index] || p->frames>=MAX_IMAGE_PAGES+USER_STACK_PAGES+4) return false;
    uintptr_t addr=(uintptr_t)pages(1);
    if (!addr) return false;
    uint64_t nx=!(flags&PF_X) && has_nx()?NX:0;
    p->pt[index]=addr|P|USER|(flags&PF_W?RW:0)|nx;
    p->frames++;
    return true;
}
static bool make_space(Image *p) {
    p->root=pages(4);
    if (!p->root) return false;
    p->frames=4;
    uint64_t *pdpt=p->root+512,*pd=pdpt+512;
    p->pt=pd+512;
    p->root[0]=(uintptr_t)pdpt|P|RW|USER;
    pdpt[0]=0x3000|P|RW;
    pdpt[3]=0x4000|P|RW;
    pdpt[1]=(uintptr_t)pd|P|RW|USER;
    pd[0]=(uintptr_t)p->pt|P|RW|USER;
    for (unsigned i=STACK;i<512;i++) if (!new_page(p,i,PF_R|PF_W)) return false;
    return true;
}
static bool load(Image *p,const uint8_t *bytes,size_t size) {
    Elf e;
    if (size<sizeof(e)) return false;
    memcpy(&e,bytes,sizeof(e));
    const uint8_t wanted[]={127,'E','L','F',2,1,1};
    for (unsigned i=0;i<sizeof(wanted);i++) if (e.ident[i]!=wanted[i]) return false;
    if (e.machine!=62 || e.type!=2 || e.version!=1 || e.ehsize!=sizeof(e) ||
        e.phentsize!=sizeof(Segment) || e.phnum>8 || !e.phnum ||
        e.phoff>size || sizeof(Segment)*e.phnum>size-e.phoff) return false;
    if (!make_space(p)) return false;
    bool entry=false;
    for (unsigned i=0;i<e.phnum;i++) {
        Segment s;
        memcpy(&s,bytes+e.phoff+i*sizeof(s),sizeof(s));
        if (s.type!=1) return false;
        if (!s.memsz && !s.filesz) continue;
        if (s.flags!=RX && s.flags!=(PF_R|PF_W) && s.flags!=PF_R) return false;
        if (s.vaddr<USER_BASE || s.vaddr%PAGE || s.vaddr>=USER_BASE+(STACK-1)*PAGE ||
            s.memsz>USER_BASE+(STACK-1)*PAGE-s.vaddr || s.filesz>s.memsz ||
            s.offset>size || s.filesz>size-s.offset) return false;
        if (s.flags==RX && e.entry>=s.vaddr && e.entry-s.vaddr<s.filesz) entry=true;
        for (size_t pos=0;pos<s.memsz;pos+=PAGE) {
            unsigned k=(s.vaddr+pos-USER_BASE)/PAGE;
            if (!new_page(p,k,s.flags)) return false;
            if (pos<s.filesz)
                memcpy((void *)(p->pt[k]&PHYSICAL),bytes+s.offset+pos,min(PAGE,s.filesz-pos));
        }
    }
    if (!entry) return false;
    p->entry=e.entry;
    return true;
}

/* Accept only complete images. No partial mapping is visible on failure. */
bool image_load(Image *empty,const uint8_t *bytes,size_t size) {
    *empty=(Image){0};
    if (load(empty,bytes,size)) return true;
    image_release(empty);
    return false;
}
bool validate_elf(const uint8_t *bytes,size_t size) {
    Image trial;
    if (!image_load(&trial,bytes,size)) return false;
    image_release(&trial);
    return true;
}
/* Map an immutable length-delimited snapshot in the compiler. Page
 * ownership follows the image even if a build is killed before publish. */
bool image_source(Task *task,unsigned slot,const void *bytes,unsigned size) {
    _Static_assert(MODULE_BASE%PAGE==0 && MODULE_STRIDE%PAGE==0 && MODULE_STRIDE>MODULE_BYTES,
                   "aligned source slot and guard page");
    _Static_assert(MODULE_BASE>=USER_BASE && MODULE_BASE+(MODULE_LIMIT+1)*MODULE_STRIDE
                   <=USER_BASE+(STACK-1)*PAGE,"source area");
    if (!task->build || slot>MODULE_LIMIT || size>MODULE_BYTES || !bytes) return false;
    Image *p=&task->image;
    unsigned base=(MODULE_BASE-USER_BASE+slot*MODULE_STRIDE)/PAGE;
    unsigned count=(size+PAGE-1)/PAGE;
    for (unsigned i=0;i<count;i++) {
        if (!new_page(p,base+i,PF_R)) {
            while (i) {
                unsigned k=base+--i;
                release((void *)(p->pt[k]&PHYSICAL),1);
                p->pt[k]=0;
                p->frames--;
            }
            return false;
        }
        unsigned off=i*PAGE;
        memcpy((void *)(p->pt[base+i]&PHYSICAL),(const uint8_t *)bytes+off,min(PAGE,size-off));
    }
    task->frames+=count;
    return true;
}
bool user_copy(Task *p,void *dst,uint64_t addr,size_t size,bool into_user) {
    if (addr<USER_BASE || addr>=USER_END || size>USER_END-addr) return false;
    uint8_t *b=dst;
    while (size) {
        uint64_t page=p->image.pt[(addr-USER_BASE)/PAGE];
        if ((page&(P|USER))!=(P|USER)) return false;
        unsigned n=min(PAGE-addr%PAGE,size);
        uint8_t *mapped=(uint8_t *)(page&PHYSICAL)+addr%PAGE;
        if (into_user) {
            if (!(page&RW)) return false;
            memcpy(mapped,b,n);
        } else memcpy(b,mapped,n);
        b+=n;size-=n;addr+=n;
    }
    return true;
}
