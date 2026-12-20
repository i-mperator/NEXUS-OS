#include "document.h"

/* Rebuild only on a changed query or document. Match offsets are sorted,
 * non-overlapping, and stable while the user is moving between results. */
static struct {
    TextField key,value,line;
    uint16_t at[FILE_SIZE];
    unsigned count,current,bytes;
    int mode;
    bool replacement;
} search;

bool find_visible(void) {return search.mode!=0;}
void find_close(void) {
    search.mode=0;
    search.count=0;
}
static void select(unsigned n) {
    if (!search.count) return;
    search.current=n%search.count;
    note.anchor=search.at[search.current];
    note.cur=note.anchor+search.bytes;
}
static void scan(unsigned origin) {
    search.bytes=strlen(search.key.text);
    search.count=search.current=0;
    if (!search.bytes) return;
    unsigned first=0;
    for (unsigned i=0;i+search.bytes<=note.len;) {
        if (!starts(note.data+i,search.key.text)) {i++;continue;}
        if (i<origin) first++;
        search.at[search.count++]=i;
        i+=search.bytes;
    }
    select(first);
}
bool find_marked(unsigned offset) {
    unsigned lo=0,hi=search.count;
    while (lo<hi) {
        unsigned mid=(lo+hi)/2;
        if (search.at[mid]<=offset) lo=mid+1;else hi=mid;
    }
    return lo && offset<search.at[lo-1]+search.bytes;
}
static void selected_text(void) {
    if (begin()==end() || end()-begin()>=sizeof(search.key.text)) return;
    const char *s=note.data+begin();
    unsigned cols=0;
    while (s<note.data+end()) {
        int c=codepoint(&s);
        if (c<32 || ++cols>32) return;
    }
    memcpy(search.key.text,note.data+begin(),end()-begin());
    search.key.text[end()-begin()]=0;
}
void find_show(int key) {
    if (!search.mode) selected_text();
    search.mode=key;
    search.replacement=false;
    search.count=0;
    if (key=='g') {field_set(&search.line,"");return;}
    search.key.anchor=0;
    search.key.cursor=strlen(search.key.text);
    scan(begin());
}
static void jump(void) {
    unsigned n;
    if (decimal(search.line.text,&n) && n>=1) {
        for (unsigned i=0;i<note.rows;i++) if (note.logical[i]==n) {
            note.cur=note.anchor=note.line[i];
            find_close();
            return;
        }
    }
    popup("Такой строки нет");
}
static void substitute(bool all) {
    if (!search.count) return;
    unsigned bytes=strlen(search.value.text);
    unsigned n=all?search.count:1;
    if (note.len-search.bytes*n+bytes*n>FILE_SIZE) {
        popup("Результат не поместится в документ");
        return;
    }
    if (!all) {
        document_replace(begin(),end(),search.value.text,bytes);
        scan(note.cur);
        return;
    }
    static char out[FILE_SIZE];
    unsigned old=0,new=0;
    for (unsigned i=0;i<n;i++) {
        unsigned length=search.at[i]-old;
        memcpy(out+new,note.data+old,length);
        new+=length;
        memcpy(out+new,search.value.text,bytes);
        new+=bytes;
        old=search.at[i]+search.bytes;
    }
    memcpy(out+new,note.data+old,note.len-old);
    new+=note.len-old;
    if (document_replace(0,note.len,out,new))
        document_select(search.at[0]+bytes,search.at[0]+bytes);
    find_close();
    char result[96];
    fmt(result,sizeof(result),"Заменено %u     Ctrl+Z   Отменить",n);
    popup(result);
}
void find_key(int code) {
    if (search.mode=='g') {
        if (code==13) {jump();return;}
        if (code>=32 && code<127 && !(input.modifiers&CTRL) &&
            (code<'0' || code>'9' || (strlen(search.line.text)>=4 && search.line.cursor==search.line.anchor))) return;
        field_edit(&search.line,code,4,true);
        return;
    }
    if (code==9 && search.mode=='h') {search.replacement=!search.replacement;return;}
    if (code==13 && search.mode=='h' && (input.modifiers&CTRL)) {substitute(true);return;}
    if (code==13 && search.replacement) {substitute(false);return;}
    if (code==13 || code==KEY_UP || code==KEY_DOWN) {
        bool back=code==KEY_UP || (code==13 && (input.modifiers&SHIFT));
        if (search.count) select(search.current+(back?search.count-1:1));
        return;
    }
    if (search.replacement) field_key(&search.value,code,false);
    else {
        unsigned from=begin();
        field_key(&search.key,code,false);
        scan(from);
    }
}
void find_click(int x,int y) {
    if (y<11 || y>=45) return;
    if (search.mode=='g') {
        if (x>=128 && x<256) field_click(&search.line,x-128);
        if (x>=271 && x<403) jump();
    } else if (x>=16 && x<326) {
        search.replacement=false;
        field_click(&search.key,x-16);
    } else if (search.mode=='h') {
        if (x>=344 && x<654) {
            search.replacement=true;
            field_click(&search.value,x-344);
        }
    } else {
        if (x>=337 && x<389) find_key(KEY_UP);
        if (x>=397 && x<449) find_key(KEY_DOWN);
        if (x>=457 && x<570) find_show('h');
        if (x>=578 && x<656) find_close();
    }
}
void find_draw(int x,int y,int h) {
    if (search.mode=='g') {
        text(x+20,y+18,BODY,MUTED,"Строка");
        field_draw(&search.line,x+128,y+11,128,true);
        button(x+271,y+12,132,"Перейти",true);
        text(x+20,y+406,SMALL,MUTED,"Введи номер строки и нажми Enter        Esc   Отмена");
        return;
    }
    field_draw(&search.key,x+16,y+11,310,!search.replacement);
    if (!*search.key.text) text(x+31,y+18,BODY,MUTED,"Найти");
    if (search.mode=='h') {
        field_draw(&search.value,x+344,y+11,310,search.replacement);
        if (!*search.value.text) text(x+359,y+18,BODY,MUTED,"Заменить на");
    } else {
        button(x+337,y+12,52,"←",false);
        button(x+397,y+12,52,"→",false);
        button(x+457,y+12,113,"Замена",false);
        button(x+578,y+12,78,"Готово",true);
    }
    char info[112];
    if (search.count) fmt(info,sizeof(info),"Совпадение %u из %u",search.current+1,search.count);
    else copystr(info,sizeof(info),search.bytes?"Ничего не найдено":"Поиск по тексту");
    text(x+20,y+406,SMALL,search.count?MINT:AMBER,info);
    text(x+20,y+h-22,SMALL,MUTED,search.mode=='h'?
        "Tab   Сменить поле      Enter   Найти / заменить      Ctrl+Enter   Все      Esc   Готово":
        "Enter   Дальше      Shift+Enter   Назад      Ctrl+H   Заменить      Esc   Готово");
}
