#pragma once
#include "task.h"

bool ambient_valid(const char *key);
const char *ambient_choice(void);
bool ambient_active(void);
bool ambient_has(const Task *task);
bool ambient_start(const char *key);
void ambient_reset(void);
void ambient_pin(Task *task);
void ambient_handoff(const Task *compiler,const Task *child);
bool ambient_attach(Task *task);
void ambient_release(Task *task);
bool ambient_draw(void);
