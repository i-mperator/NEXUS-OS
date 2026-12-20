#pragma once
#include "task.h"

/* In-memory runs from Notes. Compiler, candidate and displayed process
 * are distinct until the new run produces a complete result. */
enum {NOTES_WIDTH=672,SKETCH_WIDTH=340};
bool sketch_open(void);
void sketch_run(void);
void sketch_close(void);
void sketch_changed(void);
void sketch_tick(void);
void sketch_draw(int x,int y,int h);
void sketch_refresh(int x,int y);
void sketch_click(int x,int y);
bool sketch_key(int code);
void sketch_blur(void);
void sketch_drag(int x,int y);
void sketch_handoff(unsigned compiler,unsigned child);
struct BuildError;
void sketch_diagnostic(unsigned compiler,const struct BuildError *error);
void sketch_release(Task *p);
bool sketch_owns(const Task *p);
void sketch_result(Task *p,unsigned n,bool is_signed);
bool sketch_frame(Task *p,const uint8_t *pixels);
void sketch_score(Task *p,const uint8_t *notes,unsigned bpm);
uint64_t sketch_prepare(Task *p);
void sketch_present(Task *p);
void sketch_filter_hint(Task *p);
bool sketch_wake(Task *p);
