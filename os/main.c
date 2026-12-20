#include "settings.h"
#include "ambient.h"
#include "music.h"
#include "ui.h"
#include "audio.h"
#include "desktop.h"
#include "fs.h"
#include "task.h"
#include "console.h"
#include "arch.h"
#include "base.h"
extern uint8_t __bss_start[],__bss_end[];

static void memory_test(void) {
    unsigned before=mem_free();
    uint32_t *p=pages(3);
    void *q=pages(1);
    if (!p || !q || p==q || pages(0) || pages(before)) panic("allocator");
    p[2301]=0x12345678;
    release(p,3);
    uint32_t *r=pages(3);
    if (r!=p || r[2301]) panic("page reuse");
    release(r,3);
    release(q,1);
    if (before!=mem_free()) panic("page leak");
    logf("MEM reuse OK\n");
}
__attribute__((section(".entry")))
void start(void) {
    memset(__bss_start,0,(uintptr_t)__bss_end-(uintptr_t)__bss_start);
    serial_init();
    logf("NEXUS 0.3 / x86-64\n");
    memory_init();
    memory_test();
    arch_init();
    fs_init();
    interrupts_on();
    audio_init();
    settings_read();
    music_init();
    desktop_init();
    if (preferences.autoplay && audio_ready()) music_toggle();
    console_init();
    if (*preferences.wallpaper) ambient_start(preferences.wallpaper);
    for (;;) {
        audio_service();
        terminal_poll();
        audio_service();
        desktop_update();
        audio_service();
        interrupts_off();
        if (!schedule()) idle();
        interrupts_on();
    }
}
