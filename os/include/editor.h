#pragma once
#include "ui.h"
#include "fs.h"

/* Insertion points are UTF-8 byte offsets. Single-line controls accept the
 * ASCII and Cyrillic characters available from the system keyboard. */
typedef struct {
    char text[145];
    unsigned cursor,anchor;
} TextField;
void clipboard_write(const char *text,unsigned n);
const char *clipboard_read(void);
void terminal_clipboard(bool paste);

void field_edit(TextField *field,int key,unsigned limit,bool ascii);
void field_set(TextField *field,const char *value);
void field_key(TextField *field,int key,bool filename);
void field_draw(const TextField *field,int x,int y,int w,bool focus);
void field_click(TextField *field,int rel_x);
int typed_char(int key,char utf8[2]);

typedef const char *(*NameAction)(const char *name);
void filename_begin(int owner,const char *title,const char *suggestion,NameAction accept);
void filename_cancel(void);
bool filename_open(int owner);
void filename_draw(int x,int y,int w,int h);
void filename_click(int x,int y);
void filename_key(int code);

bool notes_executable(int index);
void notes_load(int index);
void notes_tab(int index);
void notes_library(const char *name);
void notes_named(int owner,bool source);
void notes_renamed(const char *old,unsigned revision,const char *name);
