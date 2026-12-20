#pragma once
#include "fs.h"
#include "music.h"
#include "card.h"

enum { TRACKS=3, ROW_BYTES=2*COLUMNS+1, SCORE_BYTES=9+BARS*ROW_BYTES };
typedef struct {
    Score score;
    char path[FILE_NAME];
    CardRef card;
    unsigned revision;
    int preset;
    bool modified,manual;
} Tune;
typedef struct {
    const char *key,*title;
    Score score;
} Preset;
extern Preset album[TRACKS];
extern Tune tune;
extern bool playlist;
void tracks_init(void);
int track_id(const char *key);
bool track_preset(Tune *out,int id);
bool track_file(Tune *out,const char *name);
bool track_extension(const char *name);
bool score_decode(const uint8_t *bytes,unsigned size,Score *out);
unsigned score_encode(const Score *s,char *buffer);
void track_fresh(Tune *song);
bool music_is_card(const CardRef *card);
bool music_card(const CardRef *source,const Score *score,bool wallpaper);
const char *track_save(Tune *track,const char *name,bool copy);
