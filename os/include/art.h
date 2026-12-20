#pragma once
#include "task.h"

enum { ART_W=32,ART_H=24,ART_FRAMES=4,ART_DATA=8+4*INK_COUNT,ART_BYTES=ART_DATA+ART_W*ART_H*ART_FRAMES };
bool art_extension(const char *name);
bool art_valid(const uint8_t *bytes,unsigned n);
bool art_builtin(const Task *p);
int art_launch(const char *name);
bool art_open(int index);
void art_thumbnail(int index,int x,int y);
const char *art_help(int x,int y);
