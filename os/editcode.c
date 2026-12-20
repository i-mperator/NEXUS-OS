#include "document.h"

static unsigned line_start(unsigned pos) {
    while (pos && note.data[pos-1]!='\n') pos--;
    return pos;
}
static unsigned line_end(unsigned pos) {
    while (pos<note.len && note.data[pos]!='\n') pos++;
    return pos;
}
static void newline(void) {
    char text[2+2*64+4];
    unsigned at=begin(),base=line_start(at),spaces=0;
    while (base+spaces<at && spaces<64 && note.data[base+spaces]==' ') spaces++;
    unsigned tail=at;
    while (tail>base && note.data[tail-1]==' ') tail--;
    bool brace=tail>base && note.data[tail-1]=='{';
    unsigned indent=spaces+4*brace;
    text[0]='\n';
    memset(text+1,' ',indent);
    unsigned n=indent+1;
    if (brace && note.data[end()]=='}') {
        text[n++]='\n';
        memset(text+n,' ',spaces);
        n+=spaces;
    }
    if (document_replace(at,end(),text,n)) document_select(at+indent+1,at+indent+1);
}
static unsigned skip_spaces(unsigned pos,unsigned end) {
    while (pos<end && note.data[pos]==' ') pos++;
    return pos;
}
static bool commented(unsigned from,unsigned until) {
    bool found=false;
    for (unsigned i=from;i<until;) {
        unsigned last=line_end(i);
        unsigned first=skip_spaces(i,last);
        if (first<last) {
            if (!starts(note.data+first,"//")) return false;
            found=true;
        }
        i=last+1;
    }
    return found;
}
static void block(bool comment,bool outdent) {
    unsigned from=line_start(begin());
    unsigned until=line_end(end()-(end()>begin() && note.data[end()-1]=='\n'));
    bool remove=comment && commented(from,until);
    static char data[FILE_SIZE];
    unsigned n=0;
    for (unsigned i=from;;) {
        unsigned last=line_end(i),first=skip_spaces(i,last),start=i;
        unsigned spaces=first-i;
        const char *prefix="";
        if (comment && first<last) {
            if (remove) {
                unsigned skip=2+(first+2<last && note.data[first+2]==' ');
                start+=skip;
            } else prefix="// ";
        } else if (!comment) {
            if (outdent) start+=min(4,spaces);
            else prefix="    ";
        }
        unsigned add=strlen(prefix);
        if (n+add+last-start+(last<until)>FILE_SIZE) {popup("Файл заполнен");return;}
        if (comment && first<last) {
            memset(data+n,' ',spaces);
            n+=spaces;
            start+=spaces;
        }
        memcpy(data+n,prefix,add);n+=add;
        memcpy(data+n,note.data+start,last-start);n+=last-start;
        if (last==until) break;
        data[n++]='\n';
        i=last+1;
    }
    bool backwards=note.cur<note.anchor;
    if (document_replace(from,until,data,n))
        document_select(backwards?from+n:from,backwards?from:from+n);
}
bool code_key(int key) {
    bool control=input.modifiers&CTRL,shift=input.modifiers&SHIFT;
    if (!control && key==9 && (begin()!=end() || shift)) {
        block(false,shift);
        return true;
    }
    unsigned n=strlen(note.name);
    if (n<=4 || !same(note.name+n-4,".nex")) return false;
    if (control && key=='/') {block(true,false);return true;}
    if (!control && key==13) {newline();return true;}
    return false;
}
