#pragma once
#include "task.h"
#include "fs.h"

typedef struct BuildError {
    const char *message;
    unsigned offset;             /* mark in the root document */
    const File *file;            /* optional dependency */
    unsigned at,line,column;     /* position inside that dependency */
} BuildError;

int build_source(const char *file,bool autorun,unsigned arg);
int build_document(const char *file,unsigned arg);
int build_demo(const Resource *source,unsigned arg);
int build_transient(const char *file,unsigned arg);
int build_draft(const char *file,const char *data,unsigned len,unsigned arg);
void build_release(Task *p);
void build_handoff(Task *compiler,Task *child,const uint8_t *elf,unsigned size);
void build_io(Task *p);
