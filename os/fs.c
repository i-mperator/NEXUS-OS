#include "fs.h"
#include "console.h"

typedef struct {
    uint8_t magic[8];
    uint32_t generation,count;
    File entries[FILE_COUNT];
    char label[FILE_NAME];
    uint8_t reserved[2048-20-FILE_COUNT*sizeof(File)-FILE_NAME];
    uint32_t sum;
} Metadata;
_Static_assert(sizeof(File)==40 && sizeof(Metadata)==2048,"Home v1 layout");
typedef uint8_t Storage[FILE_COUNT][2][FILE_SIZE];
static Storage *storage;
static Metadata slots[2];
static unsigned current;
static Mount mount;
static bool previous_ok;

static unsigned sector(unsigned i,unsigned bank) {
    return 8+(2*i+bank)*(FILE_SIZE/512);
}
bool fs_name_valid(const char *s) {
    if (!*s || *s=='.') return false;
    for (unsigned i=0;i<FILE_NAME;i++) {
        char c=s[i];
        if (!c) return true;
        if ((c<'a'||c>'z') && (c<'A'||c>'Z') && (c<'0'||c>'9') && c!='.' && c!='_' && c!='-') return false;
    }
    return false;
}
static bool valid_metadata(const Metadata *m,const char *magic) {
    if (m->sum!=crc32(m,sizeof(*m)-4) || m->count!=FILE_COUNT) return false;
    for (int i=0;i<8;i++) if (m->magic[i]!=magic[i]) return false;
    for (unsigned i=0;i<FILE_COUNT;i++) {
        const File *f=m->entries+i;
        if (f->bank>=2) return false;
        if (!f->name[0]) continue;
        if (!fs_name_valid(f->name) || f->size>FILE_SIZE) return false;
        for (unsigned j=0;j<i;j++) if (same(f->name,m->entries[j].name)) return false;
    }
    return true;
}
static bool valid_slot(unsigned id) {
    Metadata *m=slots+id;
    if (!ata_read(id*4,m,4) || !valid_metadata(m,"NXHOME01")) return false;
    for (unsigned i=0;i<FILE_COUNT;i++) {
        const File *f=m->entries+i;
        if (!f->name[0]) continue;
        uint8_t *body=(*storage)[i][f->bank];
        if (!ata_read(sector(i,f->bank),body,FILE_SIZE/512) || f->sum!=crc32(body,f->size)) return false;
    }
    return true;
}
static void scan_snapshots(void);
void fs_init(void) {
    storage=pages(sizeof(Storage)/PAGE);
    if (!storage) panic("home buffers");
    if (!ata_probe()) {
        mount=FS_RAM;
        slots[0].generation=1;
        slots[0].count=FILE_COUNT;
        memcpy(slots[0].magic,"NXHOME01",8);
        logf("HOME volatile\n");
        return;
    }
    bool a=valid_slot(0),b=valid_slot(1);
    if (!a && !b) {
        memset(slots,0,sizeof(slots));
        mount=FS_READONLY;
        logf("HOME invalid; writes disabled\n");
        return;
    }
    current=(!a || (b && slots[1].generation>slots[0].generation));
    mount=FS_DISK;
    scan_snapshots();
    previous_ok=a && b && slots[0].generation!=slots[1].generation;
    logf("HOME disk generation=%u copies=%u\n",fs_revision(),(unsigned)a+(unsigned)b);
}
Mount fs_mode(void) {return mount;}
uint32_t fs_revision(void) {return slots[current].generation;}
const File *fs_info(unsigned i) {
    if (i>=FILE_COUNT || !slots[current].entries[i].name[0]) return NULL;
    return &slots[current].entries[i];
}
const uint8_t *fs_data(unsigned idx) {
    const File *f=fs_info(idx);
    return f?(*storage)[idx][f->bank]:NULL;
}
int fs_find(const char *s) {
    for (unsigned i=0;i<FILE_COUNT;i++) if (fs_info(i) && same(s,fs_info(i)->name)) return (int)i;
    return -1;
}
static const char *io_error(void) {
    mount=FS_READONLY;
    return "I/O failed; read-only until restart";
}
static bool publish(unsigned lba,const Metadata *m) {
    return ata_write(lba,m,3) && ata_write(lba+3,(const uint8_t *)m+1536,1);
}
static const char *commit(Metadata *next) {
    if (mount==FS_READONLY) return "read-only";
    unsigned id=current^1;
    if (fs_revision()==UINT32_MAX) return "revision limit";
    next->generation=fs_revision()+1;
    next->sum=crc32(next,sizeof(*next)-4);
    if (mount==FS_DISK) {
        /* Publish the checksummed last sector after the rest has reached disk. */
        if (!publish(id*4,next)) return io_error();
    }
    slots[id]=*next;
    current=id;
    logf("HOME commit=%u\n",fs_revision());
    previous_ok=true;
    return NULL;
}
const char *fs_write(const char *name,const void *src,size_t size) {
    if (mount==FS_READONLY) return "read-only";
    if (!fs_name_valid(name)) return "invalid name";
    if (size>FILE_SIZE) return "file too large";
    if (fs_revision()==UINT32_MAX) return "revision limit";
    int i=fs_find(name);
    if (i<0) {
        for (i=0;i<FILE_COUNT && fs_info(i);i++) {}
        if (i==FILE_COUNT) return "volume full";
    }
    Metadata next=slots[current];
    File *f=next.entries+i;
    f->bank^=1;
    uint8_t *dst=(*storage)[i][f->bank];
    memmove(dst,src,size);
    memset(dst+size,0,FILE_SIZE-size);
    if (mount==FS_DISK && !ata_write(sector(i,f->bank),dst,FILE_SIZE/512)) return io_error();
    copystr(f->name,sizeof(f->name),name);
    f->size=size;
    f->sum=crc32(dst,size);
    f->revision=fs_revision()+1;
    return commit(&next);
}
const char *fs_remove(const char *name) {
    int i=fs_find(name);
    if (i<0) return "not found";
    Metadata next=slots[current];
    next.entries[i].name[0]=0;
    return commit(&next);
}
const char *fs_rename(const char *old,const char *name) {
    int i=fs_find(old);
    if (i<0) return "not found";
    if (!fs_name_valid(name)) return "invalid name";
    if (fs_find(name)>=0) return "already exists";
    Metadata next=slots[current];
    copystr(next.entries[i].name,FILE_NAME,name);
    next.entries[i].revision=fs_revision()+1;
    return commit(&next);
}
const char *fs_undo(void) {
    if (!previous_ok) return "no previous revision";
    Metadata next=slots[current^1];
    return commit(&next);
}
/* The unused tail of a v1 disk holds four independent 254-sector extents.
 * Their data is packed, without sector padding between individual files.
 * An extent never depends on a live Home bank or another extent. */
enum {
    LIVE_END=8+2*FILE_COUNT*(FILE_SIZE/512),
    EXTENT=4+SNAP_BYTES/512, SCRATCH=(SNAP_BYTES+PAGE-1)/PAGE
};
_Static_assert(LIVE_END+SNAP_COUNT*EXTENT==DISK_SECTORS,"snapshot geometry");
static Snapshot catalog[SNAP_COUNT];
static unsigned changes;
static unsigned extent(unsigned slot) {return LIVE_END+slot*EXTENT;}
const Snapshot *fs_snapshot(unsigned slot) {return slot<SNAP_COUNT?catalog+slot:NULL;}
unsigned fs_snapshot_changes(void) {return changes;}

static bool inspect(Metadata *m,Snapshot *out) {
    if (!valid_metadata(m,"NXSAVE01") || !fs_name_valid(m->label)) return false;
    Snapshot s={.revision=m->generation};
    copystr(s.name,sizeof(s.name),m->label);
    for (unsigned i=0;i<FILE_COUNT;i++) if (m->entries[i].name[0]) {
        s.bytes+=m->entries[i].size;
        s.files++;
    }
    if (s.bytes>SNAP_BYTES) return false;
    *out=s;
    return true;
}
static void scan_snapshots(void) {
    Metadata m;
    for (unsigned i=0;i<SNAP_COUNT;i++) {
        if (!ata_read(extent(i),&m,4)) {io_error();return;}
        const uint8_t *raw=(void *)&m;
        for (unsigned j=0;j<sizeof(m);j++) if (raw[j]) {
            if (!inspect(&m,catalog+i)) catalog[i].broken=true;
            break;
        }
    }
}
static bool transfer_blob(unsigned slot,uint8_t *data,unsigned bytes,bool write) {
    unsigned lba=extent(slot)+4;
    for (unsigned left=(bytes+511)/512;left;) {
        unsigned n=min(left,128);
        if (!(write?ata_write(lba,data,n):ata_read(lba,data,n))) return false;
        data+=n*512;
        lba+=n;
        left-=n;
    }
    return true;
}
const char *fs_capture(unsigned slot,const char *label) {
    if (mount!=FS_DISK) return "disk required";
    if (slot>=SNAP_COUNT || catalog[slot].broken || catalog[slot].name[0]) return "no free slot";
    if (!fs_name_valid(label)) return "invalid snapshot name";
    Metadata m=slots[current];
    Snapshot s;
    memcpy(m.magic,"NXSAVE01",8);
    copystr(m.label,sizeof(m.label),label);
    m.sum=crc32(&m,sizeof(m)-4);
    if (!inspect(&m,&s)) return "snapshot exceeds 128000 bytes";
    uint8_t *data=pages(SCRATCH);
    if (!data) return "out of memory";
    unsigned off=0;
    for (unsigned i=0;i<FILE_COUNT;i++) if (fs_info(i)) {
        memcpy(data+off,fs_data(i),fs_info(i)->size);
        off+=fs_info(i)->size;
    }
    bool ok=transfer_blob(slot,data,off,true);
    release(data,SCRATCH);
    if (!ok || !publish(extent(slot),&m)) return io_error();
    catalog[slot]=s;
    changes++;
    logf("SNAP saved %u at %u\n",slot+1,s.revision);
    return NULL;
}
static const char *apply_snapshot(unsigned slot,Metadata *m,uint8_t *data) {
    Snapshot s;
    if (!ata_read(extent(slot),m,4)) return io_error();
    if (!inspect(m,&s)) return "damaged snapshot";
    if (!transfer_blob(slot,data,s.bytes,false)) return io_error();
    /* Check every byte before changing even one spare bank. */
    unsigned off=0;
    for (unsigned i=0;i<FILE_COUNT;i++) {
        File *f=m->entries+i;
        if (!f->name[0]) continue;
        if (crc32(data+off,f->size)!=f->sum) return "damaged snapshot";
        off+=f->size;
    }
    off=0;
    for (unsigned i=0;i<FILE_COUNT;i++) {
        File *f=m->entries+i;
        f->bank=slots[current].entries[i].bank;
        if (!f->name[0]) continue;
        f->bank^=1;
        f->revision=fs_revision()+1;
        uint8_t *dst=(*storage)[i][f->bank];
        memcpy(dst,data+off,f->size);
        memset(dst+f->size,0,FILE_SIZE-f->size);
        if (!ata_write(sector(i,f->bank),dst,FILE_SIZE/512)) return io_error();
        off+=f->size;
    }
    memcpy(m->magic,"NXHOME01",8);
    memset(m->label,0,sizeof(m->label));
    return commit(m);
}
const char *fs_restore(unsigned slot) {
    if (mount!=FS_DISK) return "disk required";
    if (slot>=SNAP_COUNT || catalog[slot].broken) return "damaged snapshot";
    if (!catalog[slot].name[0]) return "empty slot";
    if (fs_revision()==UINT32_MAX) return "revision limit";
    Metadata m;
    uint8_t *data=pages(SCRATCH);
    if (!data) return "out of memory";
    const char *error=apply_snapshot(slot,&m,data);
    release(data,SCRATCH);
    if (error && mount==FS_DISK) {catalog[slot].broken=true;changes++;}
    return error;
}
const char *fs_forget(unsigned slot) {
    if (mount!=FS_DISK) return "disk required";
    if (slot>=SNAP_COUNT || (!catalog[slot].broken && !catalog[slot].name[0])) return "empty slot";
    Metadata zero={0};
    if (!ata_write(extent(slot),&zero,4)) return io_error();
    catalog[slot]=(Snapshot){0};
    changes++;
    logf("SNAP removed %u\n",slot+1);
    return NULL;
}

static void result(const char *error) {
    if (error) print("home: %s",error);
    else print("saved revision %u",fs_revision());
}
bool fs_command(const char *cmd,const char *s) {
    if (same(cmd,"ls")) {
        print("home %s  revision %u",mount==FS_DISK?"disk":mount==FS_RAM?"RAM":"read-only",fs_revision());
        for (unsigned i=0;i<FILE_COUNT;i++) if (fs_info(i)) print("%s   %u B",fs_info(i)->name,fs_info(i)->size);
    } else if (same(cmd,"cat")) {
        int i=fs_find(s);
        if (i<0) console("not found");
        else console_bytes(fs_data(i),fs_info(i)->size);
    } else if (same(cmd,"undo")) result(fs_undo());
    else if (same(cmd,"snapshots")) {
        for (unsigned i=0;i<SNAP_COUNT;i++) {
            const Snapshot *p=fs_snapshot(i);
            if (p->broken || !p->name[0]) print("%u  %s",i+1,p->broken?"damaged":"empty");
            else print("%u  %s  r%u  %u files  %u B",i+1,p->name,p->revision,p->files,p->bytes);
        }
    } else if (same(cmd,"snapshot")) {
        unsigned i=0;
        while (i<SNAP_COUNT && (catalog[i].broken || catalog[i].name[0])) i++;
        const char *error=fs_capture(i,s);
        if (error) print("home: %s",error);else print("snapshot %u saved",i+1);
    } else if (same(cmd,"restore") || same(cmd,"forget")) {
        unsigned i;
        if (!decimal(s,&i) || !i || i>SNAP_COUNT) console("choose a slot 1-4");
        else if (same(cmd,"restore")) result(fs_restore(i-1));
        else {
            const char *error=fs_forget(i-1);
            if (error) print("home: %s",error);else print("snapshot %u removed",i);
        }
    } else if (same(cmd,"rm")) result(fs_remove(s));
    else if (same(cmd,"write") || same(cmd,"mv")) {
        char name[FILE_NAME];
        if (!next_word(&s,name,sizeof(name))) console("missing name");
        else if (same(cmd,"mv")) result(fs_rename(name,s));
        else result(fs_write(name,s,strlen(s)));
    } else return false;
    return true;
}
