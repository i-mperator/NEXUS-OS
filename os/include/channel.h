#pragma once
#include "task.h"

void channel_command(const char *args);
int channel_pair(const char *left,const char *right,unsigned x,unsigned y);
void channel_io(Task *p);
void channel_handoff(Task *compiler,Task *child);
void channel_release(Task *p);
