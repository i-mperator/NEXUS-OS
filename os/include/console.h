#pragma once
#include "base.h"
enum Key {
    KEY_LEFT=256,KEY_RIGHT,KEY_UP,KEY_DOWN,KEY_DEL,KEY_HOME,KEY_END,
    KEY_PGUP,KEY_PGDN,KEY_F1,KEY_F2,KEY_F3,KEY_F4,KEY_F5,KEY_F6,KEY_F7,KEY_F8,KEY_F9,KEY_F10,KEY_F11,KEY_F12
};
enum {LINE=120,LINES=128};
typedef struct {
    char text[LINES][LINE+1];
    unsigned count,revision,length,cursor,offset;
    char input[LINE+1];
} Terminal;
extern Terminal terminal;
void console_init(void);
void console(const char *);
void console_bytes(const uint8_t *data,unsigned size);
void terminal_key(int key);
void terminal_poll(void);
void command(const char *s);
void print(const char *format,...);
bool next_word(const char **s,char *dst,unsigned capacity);
void power_down(void);
void reboot(void);
