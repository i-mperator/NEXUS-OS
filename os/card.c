#include "card.h"
#include "tracks.h"
#include "art.h"
#include "video.h"

/* NXV1 = magic, caption and score byte counts (little-endian), NXA1,
 * NXM1/2, UTF-8 message and the CRC32 of all preceding bytes. */
enum { HEADER=8, NOTES=HEADER+ART_BYTES, MAX_CARD=NOTES+SCORE_BYTES+CAPTION_BYTES+4 };
_Static_assert(MAX_CARD==3837 && MAX_CARD<=PAGE,"postcard fits a page");
static uint8_t scratch[MAX_CARD];

bool card_extension(const char *name) {
    unsigned n=strlen(name);
    return n>4 && same(name+n-4,".nxv");
}
bool card_key(const char *key) {
    return same(key,CARD_HOME) || (fs_name_valid(key) && card_extension(key));
}
static uint32_t stamp(const uint8_t *raw,unsigned n) {
    // CRC32 over a whole file including its own CRC has a fixed residue.
    // Compare the checked payload CRC when testing a source for changes.
    uint32_t value;
    memcpy(&value,raw+n-4,sizeof(value));
    return value;
}
bool card_current(const CardRef *source) {
    if (same(source->name,CARD_HOME)) return true;
    if (!card_extension(source->name)) return false;
    int i=fs_find(source->name);
    const File *f=fs_info(i);
    return f && f->revision==source->revision && f->size>=4 && stamp(fs_data(i),f->size)==source->stamp;
}
static bool decode(const uint8_t *raw,unsigned n,CardView *out) {
    if (!raw || n<NOTES+42+4 || n>MAX_CARD || !starts((const char *)raw,"NXV1")) return false;
    unsigned length=raw[4]+256u*raw[5],notes=raw[6]+256u*raw[7];
    if (length>CAPTION_BYTES || NOTES+notes+length+4!=n) return false;
    if (crc32(raw,n-4)!=stamp(raw,n) || !art_valid(raw+HEADER,ART_BYTES)) return false;
    CardView view={.art=raw+HEADER};
    if (!score_decode(raw+NOTES,notes,&view.score)) return false;
    memcpy(view.caption,raw+NOTES+notes,length);
    if (strlen(view.caption)!=length || !font_line(view.caption,CAPTION_LENGTH)) return false;
    view.source.stamp=stamp(raw,n);
    *out=view;
    return true;
}
bool card_read(const char *key,CardView *out) {
    if (same(key,CARD_HOME)) {
        const Resource *r=rom_find(ROM_CARD,"home.nxv");
        if (!r || r->size>MAX_CARD) return false;
        uint8_t *bytes=rom_open(r);
        if (!bytes) return false;
        memcpy(scratch,bytes,r->size);
        rom_drop(r,bytes);
        if (!decode(scratch,r->size,out)) return false;
    } else {
        if (!card_extension(key)) return false;
        int i=fs_find(key);
        const File *f=fs_info(i);
        if (!f || !decode(fs_data(i),f->size,out)) return false;
        out->source.revision=f->revision;
    }
    copystr(out->source.name,sizeof(out->source.name),key);
    return true;
}
const char *card_save(const uint8_t *art,const Score *score,const char *caption,CardRef *created) {
    if (fs_mode()==FS_READONLY) return "Диск доступен только для чтения";
    unsigned length=strlen(caption);
    if (length>CAPTION_BYTES || !font_line(caption,CAPTION_LENGTH)) return "Проверь подпись";
    if (!art_valid(art,ART_BYTES)) return "Проверь рисунок";
    memmove(scratch+HEADER,art,ART_BYTES);
    unsigned notes=score_encode(score,(char *)scratch+NOTES);
    if (!notes) return "Проверь партитуру";
    memcpy(scratch,"NXV1",4);
    scratch[4]=length;
    scratch[5]=length>>8;
    scratch[6]=notes;
    scratch[7]=notes>>8;
    memcpy(scratch+NOTES+notes,caption,length);
    unsigned n=NOTES+notes+length;
    CardRef source={.stamp=crc32(scratch,n)};
    memcpy(scratch+n,&source.stamp,4);
    unsigned i=0;
    do {fmt(source.name,sizeof(source.name),"card%u.nxv",++i);} while (fs_find(source.name)>=0);
    const char *why=fs_write(source.name,scratch,n+4);
    if (why) return same(why,"volume full")?"В папке нет свободных мест":why;
    source.revision=fs_info(fs_find(source.name))->revision;
    *created=source;
    logf("CARD saved=%s bytes=%u bpm=%u bars=%u\n",source.name,n+4,score->bpm,score->bars);
    return NULL;
}
