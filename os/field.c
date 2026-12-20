#include "editor.h"

static int translated(int key) {
    if (!input.ru || key<32 || key>126) return key;
    const char *from="`qwertyuiop[]asdfghjkl;'zxcvbnm,./~QWERTYUIOP{}ASDFGHJKL:\"ZXCVBNM<>?";
    const char *to="ёйцукенгшщзхъфывапролджэячсмитьбю.ЁЙЦУКЕНГШЩЗХЪФЫВАПРОЛДЖЭЯЧСМИТЬБЮ,";
    while (*from) {
        int c=codepoint(&to);
        if (*from++==key) return c;
    }
    return key;
}
int typed_char(int key,char utf8[2]) {
    if (key<32 || key>126) return 0;
    int c=translated(key);
    if (c<128) {utf8[0]=c;return 1;}
    utf8[0]=0xc0|(c>>6);
    utf8[1]=0x80|(c&63);
    return 2;
}
void field_set(TextField *field,const char *value) {
    copystr(field->text,sizeof(field->text),value);
    field->cursor=strlen(field->text);
    field->anchor=0;
}
static unsigned back(const char *p,unsigned n) {
    if (n) n--;
    while(n && (p[n]&0xc0)==0x80) n--;
    return n;
}
static unsigned forward(const char *p,unsigned n) {
    const char *s=p+n;
    if (*s) codepoint(&s);
    return s-p;
}
static unsigned columns(const char *p,unsigned n) {
    unsigned cols=0;
    for (unsigned i=0;i<n;i=forward(p,i)) cols++;
    return cols;
}
void field_key(TextField *field,int key,bool filename) {
    field_edit(field,key,filename?FILE_NAME-1:32,filename);
}
static bool single_line(const char *s,bool ascii) {
    if (!ascii) return font_line(s,FILE_SIZE);
    for (;*s;s++) if (*s<32 || *s>126) return false;
    return true;
}
void field_edit(TextField *field,int key,unsigned limit,bool ascii) {
    char *s=field->text;
    unsigned n=strlen(s),a=min(field->cursor,field->anchor),b=max(field->cursor,field->anchor);
    bool shift=input.modifiers&SHIFT,ctrl=input.modifiers&CTRL;
    if (ctrl) {
        if (key=='a') {field->anchor=0;field->cursor=n;return;}
        if (key=='c' || key=='x') {
            if (a==b) return;
            clipboard_write(s+a,b-a);
            if (key=='c') return;
            key=KEY_DEL;
        } else if (key!='v') return;
    }
    if (key==KEY_LEFT || key==KEY_RIGHT || key==KEY_HOME || key==KEY_END) {
        if (key==KEY_LEFT) field->cursor=!shift && a!=b?a:back(s,field->cursor);
        if (key==KEY_RIGHT) field->cursor=!shift && a!=b?b:forward(s,field->cursor);
        if (key==KEY_HOME) field->cursor=0;
        if (key==KEY_END) field->cursor=n;
        if (!shift) field->anchor=field->cursor;
        return;
    }
    char utf8[3]={0};
    const char *insert=utf8;
    unsigned bytes=0;
    if (key==8) {if (a==b) a=back(s,a);}
    else if (key==KEY_DEL) {if (a==b) b=forward(s,b);}
    else if (ctrl && key=='v') {
        insert=clipboard_read();
        bytes=strlen(insert);
        if (!bytes) return;
        if (!single_line(insert,ascii)) {popup("Нельзя вставить этот текст в поле");return;}
    } else if (key>=32 && key<=126) {
        if (ascii) {utf8[0]=key;bytes=1;}
        else bytes=typed_char(key,utf8);
    } else return;
    if (n-(b-a)+bytes>=sizeof(field->text) ||
        columns(s,a)+columns(s+b,n-b)+columns(insert,bytes)>limit) {
        if (ctrl) popup("Текст не помещается в поле");
        return;
    }
    memmove(s+a+bytes,s+b,n-b+1);
    memcpy(s+a,insert,bytes);
    field->cursor=field->anchor=a+bytes;
}
void field_click(TextField *field,int rel_x) {
    int col=max(0,(rel_x-6)/9);
    field->cursor=0;
    while (col-- && field->text[field->cursor]) field->cursor=forward(field->text,field->cursor);
    if (!(input.modifiers&SHIFT)) field->anchor=field->cursor;
}
void field_draw(const TextField *field,int x,int y,int w,bool focus) {
    roundbox(x,y,w,34,7,focus?AMBER:EDGE);
    roundbox(x+1,y+1,w-2,32,6,BLACK);
    if (focus) {
        unsigned a=columns(field->text,field->anchor),b=columns(field->text,field->cursor);
        if (a!=b) box(x+10+9*min(a,b),y+7,9*(max(a,b)-min(a,b)),20,0x305379);
        box(x+9+9*b,y+8,2,18,AMBER);
    }
    text(x+10,y+7,MONO,INK,field->text);
}
