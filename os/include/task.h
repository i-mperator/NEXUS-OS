#pragma once
#include "arch.h"
#include "abi.h"
#include "rom.h"
#define TASK_LIMIT 16
#define NAME_SIZE 24
enum State {EMPTY,RUNNING,SLEEPING,WAITING,CONNECTING,SENDING,RECEIVING};
/* An unattached ELF image owns all pages up to its transfer or release. */
typedef struct {
    uint64_t *root,*pt;
    uint64_t entry;
    unsigned frames;
} Image;
bool image_load(Image *empty,const uint8_t *bytes,size_t size);
void image_release(Image *image);
typedef struct Task {
    Frame frame;
    Image image;
    uint64_t wake,elapsed;
    unsigned pid,slices,preempts,syscalls,frames;
    enum State state;
    bool paused;
    char name[NAME_SIZE];
    const Resource *origin;
    struct {
        struct Task *peer;
        unsigned sent,received;
        bool compiling;
    } channel;
    struct FilterJob *filter;
    struct Offer *offer;
    struct Compilation *build;
    struct {
        uint8_t *pixels;
        uint32_t next_inks[INK_COUNT];
        bool recolor;
        unsigned sequence,events,motion;
        uint8_t directions;
        bool can_chime,has_phrase,background,instrument,waiting;
        uint8_t phrase[PHRASE_STEPS];
    } window;
} Task;
extern Task tasks[TASK_LIMIT];
extern unsigned active_tasks;
extern uint64_t switches,user_cycles;
int spawn(const char *name,unsigned arg);
int spawn_elf(const char *name,const void *bytes,size_t size,unsigned arg);
void task_replace_compiler(Task *p,Image image,const char *name,unsigned arg,const uint8_t *elf,unsigned size);
bool kill_task(unsigned pid);
Task *task_lookup(unsigned pid);
bool task_pause(unsigned pid,bool paused);
bool schedule(void);
void console(const char *);
bool validate_elf(const uint8_t *bytes,size_t size);
bool user_copy(Task *p,void *dst,uint64_t addr,size_t size,bool into_user);
bool image_source(Task *p,unsigned slot,const void *bytes,unsigned size);
