#include "editor.h"

/* Process-private buffers, the serial port and the host are never connected
 * to this store. UI controls transfer text on an explicit key or click. */
static char bytes[FILE_SIZE+1];

void clipboard_write(const char *text,unsigned n) {
    if (n>FILE_SIZE) return;
    memcpy(bytes,text,n);
    bytes[n]=0;
}
const char *clipboard_read(void) {return bytes;}

void terminal_clipboard(bool paste) {
    Terminal *t=&terminal;
    if (!paste) {
        if (t->length) {
            clipboard_write(t->input,t->length);
            popup("Строка скопирована");
        }
        return;
    }
    const char *s=clipboard_read();
    unsigned n=strlen(s);
    if (!n) return;
    if (t->length+n>LINE) {popup("Строка слишком длинная");return;}
    for (unsigned i=0;i<n;i++) if (s[i]<32 || s[i]>126) {
        popup("Терминал принимает одну строку ASCII");
        return;
    }
    // Never dispatch clipboard content as keystrokes or commands.
    memmove(t->input+t->cursor+n,t->input+t->cursor,t->length-t->cursor+1);
    memcpy(t->input+t->cursor,s,n);
    t->cursor+=n;
    t->length+=n;
    t->offset=0;
    t->revision++;
}
