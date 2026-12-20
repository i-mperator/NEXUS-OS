#pragma once
#include "task.h"
#include "card.h"

/* A program may offer a copy of bytes. Only Stage can ask for a write. */
bool offer_capture(Task *p,uint64_t address,uint64_t n);
bool offer_load_art(Task *compiler,int index);
bool offer_load_card(Task *compiler,const CardView *card);
const uint8_t *offer_art(const Task *task);
const char *offer_card(const Task *task);
void offer_handoff(Task *compiler,Task *child);
bool offer_restore(Task *p);
bool offer_current(const Task *p);
void offer_release(Task *p);
void offer_save(Task *p,bool copy);
bool offer_stop(const Task *p);
void offer_blur(void);
bool offer_dirty(const Task *p);
const char *offer_name(const Task *p);
