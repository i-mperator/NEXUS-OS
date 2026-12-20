#include "offer.h"
#include "editor.h"
#include "art.h"
#include "clock.h"
#include "ambient.h"

_Static_assert(OFFER_SIZE==PAGE,"one page per document");
typedef struct Offer {
    uint8_t *bytes;
    unsigned length,clean_length,clean_sum;
    bool dirty,art;
    File saved;
    CardRef card;
} Offer;
static Offer documents[TASK_LIMIT];
static unsigned saving,closing;
static uint64_t deadline;

bool offer_dirty(const Task *p) {return p->offer && p->offer->dirty;}
const char *offer_name(const Task *p) {return p->offer?p->offer->saved.name:"";}
const char *offer_card(const Task *p) {return p->offer?p->offer->card.name:"";}
const uint8_t *offer_art(const Task *p) {
    return p && p->offer && p->offer->art?p->offer->bytes:NULL;
}
void offer_blur(void) {closing=0;}
bool offer_stop(const Task *p) {
    if (!offer_dirty(p) || (p->pid==closing && ticks<deadline)) return true;
    closing=p->pid;
    deadline=ticks+3*HZ;
    popup("Есть правки. Ctrl+S сохранит их. Ещё раз Q закроет без записи");
    return false;
}
void offer_release(Task *p) {
    if (!p->offer) return;
    if (p->pid==closing) offer_blur();
    if (p->pid==saving) {
        if (filename_open(STAGE)) filename_cancel();
        saving=0;
    }
    release(p->offer->bytes,1);
    p->frames--;
    p->offer=NULL;
}
static Offer *create(Task *p) {
    uint8_t *data=pages(1);
    if (!data) return NULL;
    p->frames++;
    p->offer=&documents[p-tasks];
    *p->offer=(Offer){.bytes=data};
    return p->offer;
}
/* The launcher grants a copy of the selected file. Bind it to this
 * compiler, then to the verified built-in program in the same slot. */
bool offer_load_art(Task *compiler,int index) {
    const File *file=fs_info(index);
    if (!compiler || !compiler->build || compiler->offer || !file ||
        !art_valid(fs_data(index),file->size)) return false;
    Offer *o=create(compiler);
    if (!o) return false;
    o->saved=*file;
    o->length=o->clean_length=file->size;
    o->clean_sum=file->sum;
    o->art=true;
    memcpy(o->bytes,fs_data(index),o->length);
    return true;
}
bool offer_load_card(Task *compiler,const CardView *card) {
    if (!compiler || !compiler->build || compiler->offer || !art_valid(card->art,ART_BYTES)) return false;
    Offer *o=create(compiler);
    if (!o) return false;
    o->card=card->source;
    o->length=o->clean_length=ART_BYTES;
    o->clean_sum=crc32(card->art,ART_BYTES);
    o->art=true;
    memcpy(o->bytes,card->art,ART_BYTES);
    return true;
}
void offer_handoff(Task *compiler,Task *child) {
    if (!compiler->offer || !art_builtin(child)) return;
    child->offer=compiler->offer;
    child->frames++;
    compiler->offer=NULL;
    compiler->frames--;
}
bool offer_restore(Task *p) {
    Offer *o=p->offer;
    return !o || (o->art && art_builtin(p) && user_copy(p,o->bytes,STATE_ADDR,o->length,true));
}
bool offer_current(const Task *p) {
    if (*offer_card(p)) return card_current(&p->offer->card);
    if (!p->offer || !*offer_name(p)) return false;
    const File *saved=&p->offer->saved,*now=fs_info(fs_find(saved->name));
    return now && now->size==saved->size && now->sum==saved->sum && now->revision==saved->revision;
}
bool offer_capture(Task *p,uint64_t address,uint64_t n) {
    // Invalid transfers leave even a partially overlapping previous
    // document intact. No user address is retained between calls.
    static uint8_t data[OFFER_SIZE];
    if (!p->window.pixels || !n || n>OFFER_SIZE || !user_copy(p,data,address,n,false)) return false;
    Offer *o=p->offer?p->offer:create(p);
    if (!o) return false;
    unsigned i=0;
    if (n==o->length) {
        while (i<n && o->bytes[i]==data[i]) i++;
        if (i==n) return true;
    }
    unsigned sum=crc32(data,n);
    o->art=art_valid(data,n);
    if (!o->length && !p->window.sequence) {
        o->clean_length=n;
        o->clean_sum=sum;
    }
    memcpy(o->bytes,data,n);
    o->length=n;
    o->dirty=o->clean_length!=n || o->clean_sum!=sum;
    if (ambient_has(p) && art_builtin(p)) clock_choose(offer_art(p));
    if (closing==p->pid) offer_blur();
    return true;
}

static const char *write_offer(Task *p,const char *name,bool copy) {
    Offer *o=p->offer;
    if (o->art && !art_extension(name)) return "Укажи имя с расширением .nxa";
    if (!o->art && art_extension(name)) return "Файл не содержит рисунок NXA1";
    const File *before=fs_info(fs_find(name));
    if (copy && before) return "Такой файл уже есть";
    if (!copy && (!same(name,o->saved.name) || !offer_current(p)))
        return "Файл изменился. Ctrl+Shift+S создаст копию";
    if (fs_mode()==FS_READONLY) return "Диск доступен только для чтения";
    const char *error=fs_write(name,o->bytes,o->length);
    if (error) return same(error,"volume full")?"В папке нет свободных мест":error;
    o->saved=*fs_info(fs_find(name));
    o->card=(CardRef){0};
    o->clean_sum=o->saved.sum;
    o->clean_length=o->length;
    o->dirty=false;
    offer_blur();
    logf("OFFER saved=%s pid=%u bytes=%u\n",name,p->pid,o->length);
    char message[96];
    fmt(message,sizeof(message),fs_mode()==FS_DISK?"Сохранено в Home   %s":"В памяти до перезапуска   %s",name);
    popup(message);
    repaint_app(STAGE);
    return NULL;
}
static const char *save_copy(const char *name) {
    Task *p=task_lookup(saving);
    if (!p || !p->offer) return "Сцена закрыта";
    if (p->offer->art && !art_extension(name)) {
        unsigned len=strlen(name);
        for (unsigned i=0;i<len;i++) if (name[i]=='.') return "Укажи имя с расширением .nxa";
        if (len+4>=FILE_NAME) return "Нужно место для расширения .nxa";
        char path[FILE_NAME];
        fmt(path,sizeof(path),"%s.nxa",name);
        return write_offer(p,path,true);
    }
    return write_offer(p,name,true);
}
void offer_save(Task *p,bool copy) {
    const char *name=offer_name(p);
    char fresh[FILE_NAME];
    if (copy || !*name) {
        unsigned i=1;
        do {fmt(fresh,sizeof(fresh),p->offer->art?"glass%u.nxa":"export%u.bin",i++);} while (fs_find(fresh)>=0);
        if (copy) {
            saving=p->pid;
            filename_begin(STAGE,"Сохранить копию",fresh,save_copy);
            return;
        }
        name=fresh;
        copy=true;
    }
    const char *error=write_offer(p,name,copy);
    if (error) popup(error);
}
