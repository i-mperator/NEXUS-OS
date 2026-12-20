#include "tracks.h"
#include "rom.h"

Preset album[TRACKS]={
    {"orbit","Орбита",{.bpm=104}},
    {"polar","Север",{.bpm=76}},
    {"rain","Ливень",{.bpm=128}},
};
extern uint32_t nex_score(uint32_t t);

void tracks_init(void) {
    for (unsigned i=0;i<SCORE_STEPS;i++) album[0].score.pattern[i]=nex_score(i);
    album[0].score.bars=BARS;
    for (int id=1;id<TRACKS;id++) {
        char file[FILE_NAME];
        fmt(file,sizeof(file),"%s.bin",album[id].key);
        const Resource *r=rom_find(ROM_DATA,file);
        if (!r || r->size!=SCORE_STEPS) continue;
        void *bytes=rom_open(r);
        if (!bytes) continue;
        memcpy(album[id].score.pattern,bytes,SCORE_STEPS);
        album[id].score.bars=BARS;
        rom_drop(r,bytes);
    }
}
int track_id(const char *key) {
    for (int i=0;i<TRACKS;i++) if (same(key,album[i].key)) return i;
    return -1;
}
bool track_preset(Tune *out,int id) {
    if (id<0 || id>=TRACKS || !album[id].score.bars) return false;
    *out=(Tune){.score=album[id].score,.preset=id};
    fmt(out->path,sizeof(out->path),"%s.nxm",album[id].key);
    return true;
}
bool track_extension(const char *name) {
    unsigned n=strlen(name);
    return n>4 && same(name+n-4,".nxm");
}
static int hex(unsigned char v) {
    if (v>='0' && v<='9') return v-'0';
    if (v>='A' && v<='F') return v-'A'+10;
    return -1;
}
bool score_decode(const uint8_t *d,unsigned size,Score *out) {
    if (!d || size<9+ROW_BYTES || (size-9)%ROW_BYTES || size>SCORE_BYTES) return false;
    Score candidate={.bars=(size-9)/ROW_BYTES};
    if (!starts((const char *)d,candidate.bars==1?"NXM1\n":"NXM2\n") || d[8]!='\n') return false;
    for (unsigned i=5;i<8;i++) {
        if (d[i]<'0' || d[i]>'9') return false;
        candidate.bpm=candidate.bpm*10+(d[i]-'0');
    }
    if (candidate.bpm<60 || candidate.bpm>180) return false;
    for (unsigned i=0;i<candidate.bars*COLUMNS;i++) {
        unsigned pos=9+i*2+i/COLUMNS;
        int a=hex(d[pos]),b=hex(d[pos+1]);
        if (a<0 || b<0 || (i%COLUMNS==COLUMNS-1 && d[pos+2]!='\n')) return false;
        candidate.pattern[i]=a*16+b;
    }
    *out=candidate;
    return true;
}
unsigned score_encode(const Score *s,char *buffer) {
    if (s->bpm<60 || s->bpm>180 || !s->bars || s->bars>BARS) return 0;
    fmt(buffer,10,"NXM%u\n%03u\n",s->bars==1?1u:2u,s->bpm);
    unsigned len=9;
    for (unsigned i=0;i<s->bars*COLUMNS;i++) {
        fmt(buffer+len,3,"%02x",(unsigned)s->pattern[i]);
        len+=2;
        if (i%COLUMNS==COLUMNS-1) buffer[len++]='\n';
    }
    return len;
}
void track_fresh(Tune *song) {
    unsigned i=0;
    do {fmt(song->path,sizeof(song->path),"take%u.nxm",++i);} while (fs_find(song->path)>=0);
}
bool track_file(Tune *out,const char *name) {
    if (card_key(name)) {
        CardView card;
        if (!card_read(name,&card)) return false;
        *out=(Tune){.score=card.score,.card=card.source,.preset=-1};
        track_fresh(out);
        return true;
    }
    int idx=fs_find(name);
    if (idx<0 || !track_extension(name)) return false;
    Tune next={.revision=fs_info(idx)->revision,.preset=-1};
    if (!score_decode(fs_data(idx),fs_info(idx)->size,&next.score)) return false;
    copystr(next.path,sizeof(next.path),name);
    *out=next;
    return true;
}
const char *track_save(Tune *track,const char *name,bool copy) {
    if (!track_extension(name)) return "Укажи расширение .nxm";
    int idx=fs_find(name);
    if (copy && idx>=0) return "Такой файл уже есть";
    if (!copy && ((idx>=0 && (!track->revision || fs_info(idx)->revision!=track->revision)) ||
                  (idx<0 && track->revision))) return "Файл изменился. Сохрани копию";
    char buffer[SCORE_BYTES];
    unsigned len=score_encode(&track->score,buffer);
    if (!len) return "Не удалось записать партитуру";
    const char *why=fs_write(name,buffer,len);
    if (why) return why;
    track->revision=fs_info(fs_find(name))->revision;
    track->card=(CardRef){0};
    if (copy) {
        copystr(track->path,sizeof(track->path),name);
        track->preset=-1;
    }
    track->modified=track->manual=false;
    return NULL;
}
