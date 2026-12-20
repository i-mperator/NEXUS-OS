#pragma once
#include "editor.h"

/* In-memory model for the active document. Only document_replace()
 * changes an edit range. Positions and lengths always refer to bytes. */
enum {COLS=65,ROWS=16,GUTTER=66};
typedef struct {
    char name[FILE_NAME],data[FILE_SIZE+1];
    unsigned len,cur,anchor,revision,argument,version;
    unsigned line[FILE_SIZE+2],rows,view;
    uint16_t logical[FILE_SIZE+1];
    bool modified;
} Document;
extern Document note;
static inline unsigned begin(void) {return min(note.cur,note.anchor);}
static inline unsigned end(void) {return max(note.cur,note.anchor);}
void notes_clear_diagnostic(void);
void notes_reflow(void);
struct BuildError;
void notes_mark_error(const struct BuildError *error,bool jump);
bool document_replace(unsigned start,unsigned stop,const char *s,unsigned size);
void document_select(unsigned anchor,unsigned cursor);
void document_saved(void);
void document_reset(void);
void document_history(bool redo);
unsigned tab_count(void);
unsigned tab_current(void);
const char *tab_name(unsigned i);
bool tab_dirty(unsigned i);
int tab_find(const char *name);
bool tab_matches(unsigned i,const File *file);
bool tab_add(void);
bool tab_select(unsigned i);
void tab_close(void);
void tab_renamed(const char *old,unsigned revision,const char *name);
const uint8_t *document_draft(const char *name,File *info);
bool code_key(int key);
bool find_visible(void);
void find_close(void);
void find_show(int key);
void find_key(int code);
void find_draw(int x,int y,int h);
void find_click(int x,int y);
bool find_marked(unsigned offset);
