#pragma once
#include "task.h"
/* Kept by the caller until completion or cancellation. A null result
 * denotes failure, also when a process exits without producing output. */
typedef struct {
    unsigned pid;
    void (*receive)(const uint8_t *data,unsigned len);
} FilterPreview;
const char *filter_preview(FilterPreview *target,const char *program,int index,unsigned arg);
const char *filter_calculate(FilterPreview *target,const char *expression);
void filter_command(const char *args);
void filter_note(bool report);
void filter_handoff(Task *compiler,Task *child,const uint8_t *elf,unsigned n);
void filter_release(Task *task);
void filter_io(Task *task);
