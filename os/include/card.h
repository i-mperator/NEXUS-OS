#pragma once
#include "fs.h"
#include "music.h"

#define CARD_HOME "haven"
enum { CAPTION_LENGTH=48, CAPTION_BYTES=CAPTION_LENGTH*3 };

/* A postcard is read-only. Keep its identity separate from either
 * editor's writable path, even after a Save As. */
typedef struct {
    char name[FILE_NAME];
    uint32_t revision,stamp;
} CardRef;
typedef struct {
    CardRef source;
    Score score;
    char caption[CAPTION_BYTES+1];
    const uint8_t *art;
} CardView;
bool card_extension(const char *name);
bool card_key(const char *key);
bool card_current(const CardRef *source);
/* art is borrowed until the next card or filesystem operation. */
bool card_read(const char *key,CardView *out);
const char *card_save(const uint8_t *art,const Score *score,const char *caption,CardRef *created);

void card_compose(const uint8_t *art);
bool card_open(const char *name);
bool card_visible(void);
bool card_return(void);
void card_tick(void);
void card_draw(int x,int y,int w,int h);
void card_keypress(int code);
void card_click(int x,int y);
