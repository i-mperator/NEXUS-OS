#include "document.h"
#include "art.h"
#include "card.h"
#include "filter.h"
#include "sketch.h"
#include "fs.h"
#include "build.h"

static struct {
    int compiler;
    unsigned offset;
    char text[192];
    File link;
    unsigned at;
    char message[96];
} diagnostic;
void notes_clear_diagnostic(void) {
    diagnostic.compiler=-1;
    diagnostic.text[0]=0;
    diagnostic.link.name[0]=0;
}
static unsigned next_char(unsigned i) {
    if (i>=note.len) return note.len;
    const char *s=note.data+i;
    codepoint(&s);
    return s-note.data;
}
static unsigned prev_char(unsigned i) {
    if (!i) return 0;
    unsigned start=i-1;
    while (start && i-start<4 && (note.data[start]&0xc0)==0x80) start--;
    return next_char(start)==i?start:i-1;
}
static unsigned location(unsigned *col) {
    unsigned row=0;
    while (row+1<note.rows && note.line[row+1]<=note.cur) row++;
    *col=0;
    for (unsigned i=note.line[row];i<note.cur;i=next_char(i)) ++*col;
    return row;
}
static Color color[FILE_SIZE];
static bool digit(char c) {return c>='0' && c<='9';}
static bool word(char c) {return digit(c) || (c>='a' && c<='z') || (c>='A' && c<='Z') || c=='_';}
static const char *explain(const char *error) {
    static const struct {const char *id,*label;} labels[]={
        {"module unavailable","Модуль недоступен"},
        {"module has unsaved edits","Сначала сохрани правки в модуле"},
        {"expected a function call","Здесь нужен вызов функции"},
        {"module cycle","Цикл в подключении модулей"},
        {"limit of 8 modules","Можно подключить до восьми файлов"},
        {"imports must precede declarations","Поставь use в начале файла"},
        {"expected a module in double quotes","Укажи имя модуля в двойных кавычках"},
        {"expected a simple .nex module name","Нужно имя .nex без пути, до 23 символов"},
        {"library imports must start with @","Имя библиотеки начинается с @"},
        {"unknown variable","Неизвестная переменная"},
        {"unknown constant","Константа ещё не объявлена"},
        {"unknown record","Такой тип записи ещё не объявлен"},
        {"expected record","Поле доступно только у записи"},
        {"expected matching record","Нужна запись того же типа"},
        {"unknown field","В записи нет такого поля"},
        {"expected integer or bool field","В поле нужен целый тип или bool"},
        {"array length must be positive","Число элементов должно быть больше нуля"},
        {"record exceeds 20480 bytes","Запись занимает больше 20 480 байт"},
        {"record exceeds buffer","Весь тип записи должен помещаться в буфер программы"},
        {"expected array field","Здесь нужно поле-массив"},
        {"array field needs an index","Укажи индекс в квадратных скобках"},
        {"array index out of bounds","Индекс должен быть меньше длины массива"},
        {"expected closing bracket","Закрой квадратную скобку ]"},
        {"duplicate field","Имя поля уже занято"},
        {"duplicate or reserved record name","Выбери другое имя для записи"},
        {"declare records before functions","Объяви записи перед функциями"},
        {"constants cannot hold records","Ссылку на запись можно хранить в переменной"},
        {"limit of 16 records","Доступно до 16 типов записей"},
        {"limit of 128 fields","Доступно до 128 полей во всех записях"},
        {"u8 only in fields","Тип u8 доступен только для поля записи"},
        {"invalid integer literal","Проверь цифры и разделители в числе. После 0b допустимы только 0 и 1"},
        {"expected bool before ?","Перед ? нужно условие типа bool"},
        {"choice needs matching integers or two booleans","Обе ветки ? должны давать один тип — bool, u32 или i32"},
        {"expected one byte","В одинарных кавычках нужен один байт"},
        {"expected quoted literal","Проверь кавычки строки"},
        {"string exceeds buffer","Строка длиннее буфера"},
        {"unknown escape","Проверь символ после обратной косой черты"},
        {"expected two hex digits","После \\x нужны две цифры от 0 до 9 или буквы A–F"},
        {"constant is read-only","Значение константы менять нельзя"},
        {"duplicate constant","Константа уже объявлена"},
        {"duplicate variable","Имя переменной занято"},
        {"zero divisor in constant","Деление на ноль в константе"},
        {"expected enclosing loop","Переход возможен только в цикле"},
        {"unreachable statement","Эта команда не будет выполнена"},
        {"declare constants before functions","Объяви константы перед функциями"},
        {"limit of 64 constants","Доступно до 64 констант"},
        {"unknown assignment target","Переменная не объявлена"},
        {"unknown function, declare helpers first","Сначала объяви функцию"},
        {"expected identifier","Укажи имя"},
        {"expected fn","Начни с fn"},
        {"expected u32","Нужно число u32"},
        {"expected i32","Нужно число i32"},
        {"expected u32 or i32","Нужно целое число"},
        {"negative integer out of range","Минимальное число i32 равно -2147483648"},
        {"division expects three u32 or three i32","Укажи три числа одного типа"},
        {"binary operands must be u32 or matching i32","Согласуй типы чисел через i32(x) или u32(x)"},
        {"expected bool","Нужно условие bool"},
        {"expected filter(buf,len,buf[,arg]) -> u32","Нужно filter(buf, u32, buf) или ещё одно u32"},
        {"expected buf","Нужен буфер buf"},
        {"duplicate name or 64 variables","Имя занято или достигнут лимит"},
        {"duplicate function","Функция уже объявлена"},
        {"expected draw(buf,keys,t[,seed[,held[,music]]]) -> u32","Проверь параметры draw. Ожидаю buf и 2–5 чисел u32"},
        {"function requires final return","Нужен return в конце функции"},
        {"loop index is read-only","Счётчик доступен только для чтения"},
        {"expected semicolon","Пропущена точка с запятой"},
        {"expected closing parenthesis","Пропущена скобка )"},
        {"expected assignment","Пропущен знак ="},
        {"expected type annotation","Укажи тип после двоеточия"},
        {"divisor must be a nonzero literal","Нужен ненулевой числовой делитель"},
        {"output larger than 8192 bytes","Программа больше 8192 байт"},
    };
    for (unsigned i=0;i<COUNT(labels);i++) if (same(labels[i].id,error)) return labels[i].label;
    return error;
}
void notes_diagnostic(unsigned pid,unsigned index,const BuildError *error) {
    const File *in=fs_info(index);
    if (diagnostic.compiler<=0 || pid!=(unsigned)diagnostic.compiler || note.modified ||
        !in || !same(note.name,in->name) || note.revision!=in->revision || error->offset>note.len) return;
    notes_mark_error(error,true);
    if (visible(NOTES) && focused(TERM)) open_app(NOTES);
}
void notes_mark_error(const BuildError *error,bool jump) {
    unsigned offset=error->offset;
    const char *message=error->message;
    if (offset>note.len) return;
    diagnostic.compiler=-1;
    diagnostic.offset=offset;
    diagnostic.link.name[0]=0;
    if (error->file) {
        diagnostic.link=*error->file;
        diagnostic.at=error->at;
        copystr(diagnostic.message,sizeof(diagnostic.message),message);
        fmt(diagnostic.text,sizeof(diagnostic.text),"%s:%u:%u   %s",error->file->name,
            error->line,error->column,explain(message));
        logf("EDITOR module=%s line=%u column=%u byte=%u\n",error->file->name,
            error->line,error->column,error->at);
    } else copystr(diagnostic.text,sizeof(diagnostic.text),explain(message));
    repaint_app(NOTES);
    if (!jump) return;
    find_close();
    note.cur=note.anchor=offset;
    if (error->file || starts(message,"module ") || same(message,"limit of 8 modules")) {
        while (note.anchor<note.len && note.data[note.anchor]!='"') note.anchor++;
    } else if (starts(message,"unknown ") || starts(message,"duplicate ") || same(message,"expected bool") ||
        same(message,"expected u32") || same(message,"expected i32") || same(message,"expected buf") || same(message,"loop index is read-only") ||
        same(message,"expected matching record") || same(message,"u8 only in fields") ||
        same(message,"array index out of bounds") || same(message,"array length must be positive") ||
        same(message,"constant is read-only") || same(message,"expected enclosing loop"))
        while (note.anchor<note.len && word(note.data[note.anchor])) note.anchor++;
    logf("EDITOR diagnostic %s byte=%u\n",note.name,offset);
}
static void highlight(void) {
    size_t n=strlen(note.name);
    bool source=n>4 && same(note.name+n-4,".nex");
    char *s=note.data;
    for (unsigned i=0;i<note.len;) {
        unsigned first=i++;
        Color tone=INK;
        if (source && (s[first]=='"' || s[first]=='\'')) {
            while (i<note.len && s[i]!='\n') {
                if (s[i]==s[first]) {i++;break;}
                if (s[i]=='\\' && i+1<note.len && s[i+1]!='\n') i++;
                i++;
            }
            tone=0xffce88;
        } else if (source && s[first]=='/' && s[i]=='/') {
            while (i<note.len && s[i]!='\n') i++;
            tone=MUTED;
        } else if (source && word(s[first])) {
            while (i<note.len && word(s[i])) i++;
            if (digit(s[first])) tone=AMBER;
            else if (i-first<=8) {
                char name[9];
                memcpy(name,s+first,i-first);
                name[i-first]=0;
                if (same(name,"fn") || same(name,"let") || same(name,"return") || same(name,"use") ||
                    same(name,"const") || same(name,"struct") || same(name,"break") || same(name,"continue") ||
                    same(name,"for") || same(name,"in") || same(name,"while") || same(name,"match") ||
                    same(name,"if") || same(name,"else")) tone=0xe0acff;
                else if (same(name,"sizeof") || same(name,"offsetof") || same(name,"countof")) tone=BLUE;
                else if (same(name,"buf") || same(name,"bool") || same(name,"i32") || same(name,"u32") || same(name,"true") ||
                         same(name,"false") || same(name,"u8") || same(name,"i8") || same(name,"u16") ||
                         same(name,"i16")) tone=MINT;
                else if (s[i]=='(') tone=BLUE;
            }
        }
        while (first<i) color[first++]=tone;
    }
}
void notes_reflow(void) {
    highlight();
    note.rows=1;
    note.logical[0]=1;
    unsigned col=0;
    for (unsigned i=0;i<note.len;) {
        bool newline=note.data[i]=='\n';
        i=next_char(i);
        if (newline || (++col==COLS && i<note.len && note.data[i]!='\n')) {
            note.logical[note.rows]=note.logical[note.rows-1]+newline;
            note.line[note.rows++]=i;
            col=0;
        }
    }
    note.line[note.rows]=note.len;
}
static void go(unsigned row,unsigned col) {
    if (row>=note.rows) {note.cur=note.len;return;}
    note.cur=note.line[row];
    while (col-- && note.cur<note.line[row+1] && note.data[note.cur]!='\n')
        note.cur=next_char(note.cur);
    if (row+1<note.rows && note.cur==note.line[row+1]) note.cur=prev_char(note.cur);
}
static bool switching(void) {
    if (!note.modified) return true;
    open_app(NOTES);
    popup("Ctrl+S сохранить   /   Ctrl+D отменить правки");
    return false;
}
static void new_note(void) {
    if (!switching()) return;
    unsigned n=0;
    char name[FILE_NAME];
    do {fmt(name,sizeof(name),"note%u.txt",++n);} while (fs_find(name)>=0 || tab_find(name)>=0);
    copystr(note.name,sizeof(note.name),name);
    note.len=note.cur=note.revision=note.view=0;
    note.data[0]=0;
    document_reset();
    notes_reflow();
}
bool notes_executable(int idx) {
    const File *f=fs_info(idx);
    if (!f || f->size<4 || art_extension(f->name) || card_extension(f->name)) return false;
    const uint8_t *d=fs_data(idx);
    return d[0]==127 && d[1]=='E' && d[2]=='L' && d[3]=='F';
}
static void open_text(const char *name,const uint8_t *bytes,unsigned size,unsigned revision) {
    copystr(note.name,sizeof(note.name),name);
    if (size) memcpy(note.data,bytes,size);
    note.data[size]=0;
    note.len=size;
    note.cur=note.view=0;
    note.revision=revision;
    document_reset();
    notes_reflow();
    open_app(NOTES);
    logf("TAB open=%s count=%u bytes=%u\n",note.name,tab_count(),note.len);
}
static bool plain(const uint8_t *data,unsigned len) {
    for (unsigned i=0;i<len;i++) if (!data[i]) return false;
    return true;
}
static bool show_tab(unsigned i) {
    if (!tab_select(i)) return false;
    open_app(NOTES);
    return true;
}
static bool open_file(int idx,bool separate) {
    const File *file=fs_info(idx);
    if (!file) return false;
    int i=tab_find(file->name);
    if (i>=0 && (separate || (unsigned)i!=tab_current())) return show_tab(i);
    const uint8_t *data=fs_data(idx);
    if (notes_executable(idx) || art_extension(file->name) || card_extension(file->name) ||
        !plain(data,file->size)) {
        popup("Двоичный файл нельзя открыть как текст");
        return false;
    }
    if (!(separate?tab_add():switching())) return false;
    open_text(file->name,data,file->size,file->revision);
    return true;
}
void notes_tab(int idx) {open_file(idx,true);}
void notes_load(int idx) {
    const File *file=fs_info(idx);
    if (!file || art_open(idx)) return;
    if (card_extension(file->name)) {card_open(file->name);return;}
    if (notes_executable(idx)) {
        int pid=spawn(file->name,10);
        if (pid<0) popup("Не удалось запустить ELF");
        else open_app(TERM);
        return;
    }
    open_file(idx,false);
}
static bool save_note(void) {
    if (*note.name=='@') {popup("Ctrl+Shift+S   Сохранить библиотеку под новым именем");return false;}
    int idx=fs_find(note.name);
    if ((idx<0 && note.revision) || (idx>=0 && fs_info(idx)->revision!=note.revision)) {
        popup("Файл изменён. Ctrl+Shift+S сохранит копию");
        return false;
    }
    const char *error=fs_write(note.name,note.data,note.len);
    if (error) {popup(error);return false;}
    note.revision=fs_info(fs_find(note.name))->revision;
    document_saved();
    popup(fs_mode()==FS_DISK?"Сохранено на диске":"Сохранено в памяти до перезапуска");
    return true;
}
static void compile_note(bool as_filter) {
    unsigned n=strlen(note.name);
    if (as_filter && (n<=4 || !same(note.name+n-4,".nex"))) {
        popup("Выбери программу .nex");
        return;
    }
    if ((!note.revision || note.modified) && !save_note()) return;
    int idx=fs_find(note.name);
    if (idx<0 || fs_info(idx)->revision!=note.revision) {
        popup("Обнови файл перед сборкой");return;
    }
    if (as_filter) {library_document(idx,true);return;}
    open_app(TERM);
    print("NEXC  %s  (n=10)",note.name);
    notes_clear_diagnostic();
    diagnostic.compiler=build_document(note.name,10);
}
/* A new name never overwrites an existing entry. Keep the edit history
 * and cursor attached to the document when saving a copy. */
static const char *available(const char *name) {
    if (fs_find(name)>=0) return "Такой файл уже есть";
    int i=tab_find(name);
    if (i>=0 && (unsigned)i!=tab_current()) return "Имя занято другой вкладкой";
    size_t n=strlen(name);
    if (n>4 && same(name+n-4,".nex")) {
        char elf[FILE_NAME];
        copystr(elf,sizeof(elf),name);
        copystr(elf+n-4,5,".elf");
        if (fs_find(elf)>=0) return "Имя программы .elf уже занято";
    }
    return NULL;
}
/* Follow a source reference as text only. In particular a .nex file
 * containing an ELF never passes through the launch path in notes_load. */
static bool source_tab(const char *name,const File *expected) {
    int i=tab_find(name);
    int id=fs_find(name);
    const File *file=fs_info(id);
    if (expected) {
        bool stale=expected->revision && (!file || file->revision!=expected->revision ||
            file->sum!=expected->sum || file->size!=expected->size);
        if (stale || (i>=0 && !tab_matches(i,expected)) ||
            (i<0 && !expected->revision && *name!='@')) {
            popup("Модуль изменился. Обнови пробу через Ctrl+R");
            return false;
        }
    }
    if (i>=0) return show_tab(i);
    if (*name=='@') {
        const Resource *r=rom_find(ROM_LIBRARY,name+1);
        void *bytes=rom_open(r);
        bool ok=bytes && plain(bytes,r->size);
        if (!ok) popup("Библиотека NEX не найдена");
        else if ((ok=tab_add())) open_text(name,bytes,r->size,0);
        rom_drop(r,bytes);
        return ok;
    }
    if (file) return open_file(id,true);
    const char *error=available(name);
    if (error) {popup(error);return false;}
    if (!tab_add()) return false;
    open_text(name,NULL,0,0);
    popup("Новый модуль в памяти. Ctrl+S запишет файл");
    return true;
}
void notes_library(const char *name) {
    if (*name=='@' && strlen(name)<FILE_NAME) source_tab(name,NULL);
}
static unsigned spaces(unsigned i) {
    while (i<note.len) {
        char c=note.data[i];
        if (c==' ' || c=='\n' || c=='\t' || c=='\r') i++;
        else if (c=='/' && note.data[i+1]=='/')
            while (i<note.len && note.data[i]!='\n') i++;
        else break;
    }
    return i;
}
static bool import_at(char *name) {
    unsigned line=note.cur;
    while (line && note.data[line-1]!='\n') line--;
    for (unsigned i=spaces(0);i<note.len;) {
        if (!starts(note.data+i,"use")) return false;
        unsigned begin=i;
        i=spaces(i+3);
        if (note.data[i]!='"') return false;
        unsigned first=++i;
        while (i<note.len && note.data[i]!='"') i++;
        unsigned len=i-first;
        if (i==note.len || len<5 || len>=FILE_NAME) return false;
        memcpy(name,note.data+first,len);
        name[len]=0;
        if (!fs_name_valid(name+(*name=='@')) || !same(name+len-4,".nex") ||
            (*note.name=='@' && *name!='@')) return false;
        i=spaces(i+1);
        if (note.data[i]!=';') return false;
        if ((note.cur>=begin && (note.cur<=i || (note.cur==i+1 && !starts(note.data+i+1,"use")))) ||
            (line<=begin && note.cur<=begin)) return true;
        i=spaces(i+1);
    }
    return false;
}
static void follow(void) {
    if (*diagnostic.link.name) {
        File file=diagnostic.link;
        unsigned at=diagnostic.at;
        char message[sizeof(diagnostic.message)];
        copystr(message,sizeof(message),diagnostic.message);
        if (!source_tab(file.name,&file)) return;
        BuildError local={.offset=at,.message=message};
        notes_mark_error(&local,true);
        return;
    }
    char name[FILE_NAME];
    if (import_at(name)) source_tab(name,NULL);
    else popup("Поставь курсор на строку use");
}
static void suggest(char *name,const char *prefix,const char *ext) {
    unsigned n=0;
    do {fmt(name,FILE_NAME,"%s%u%s",prefix,++n,ext);} while (available(name));
}
static const char *new_named(const char *name) {
    const char *error=available(name);
    if (error) return error;
    if (!switching()) return "Сначала сохрани правки";
    copystr(note.name,sizeof(note.name),name);
    note.len=note.cur=note.view=note.revision=0;
    note.data[0]=0;
    document_reset();
    notes_reflow();
    open_app(NOTES);
    return NULL;
}
void notes_named(int owner,bool source) {
    if (!switching()) return;
    char name[FILE_NAME];
    suggest(name,source?"app":"note",source?".nex":".txt");
    filename_begin(owner,source?"Новая программа":"Новый документ",name,new_named);
}
static const char *save_as(const char *name) {
    const char *error=available(name);
    if (error) return error;
    error=fs_write(name,note.data,note.len);
    if (error) return error;
    copystr(note.name,sizeof(note.name),name);
    note.revision=fs_info(fs_find(name))->revision;
    document_saved();
    highlight();
    popup(fs_mode()==FS_DISK?"Копия сохранена":"Копия в памяти до перезапуска");
    return NULL;
}
static void save_copy(void) {
    char name[FILE_NAME];
    unsigned n=strlen(note.name);
    suggest(name,"copy",n>4 && same(note.name+n-4,".nex")?".nex":".txt");
    filename_begin(NOTES,"Сохранить копию",name,save_as);
}
void notes_renamed(const char *old,unsigned revision,const char *name) {
    tab_renamed(old,revision,name);
    if (!same(old,note.name) || revision!=note.revision) return;
    copystr(note.name,sizeof(note.name),name);
    note.revision=fs_info(fs_find(name))->revision;
    highlight();
    repaint_app(NOTES);
}
void notes_key(int code) {
    if (!*note.name) new_note();
    unsigned col,row=location(&col);
    bool shift=input.modifiers&SHIFT,ctrl=input.modifiers&CTRL;
    if (ctrl && code==9) {
        unsigned n=tab_count();
        tab_select((tab_current()+(shift?n-1:1))%n);
        return;
    }
    if (ctrl && code=='w') {tab_close();return;}
    if (ctrl && code=='j') {follow();return;}
    if (ctrl && (code=='f' || code=='h' || code=='g')) {find_show(code);return;}
    if (find_visible()) {find_key(code);return;}
    if (code_key(code)) return;
    if (code==KEY_LEFT || code==KEY_RIGHT || (code>=KEY_UP && code<=KEY_PGDN && code!=KEY_DEL)) {
        switch (code) {
        case KEY_LEFT: note.cur=(!shift && begin()!=end())?begin():prev_char(note.cur);break;
        case KEY_RIGHT: note.cur=(!shift && begin()!=end())?end():next_char(note.cur);break;
        case KEY_HOME: if (ctrl) note.cur=0;else go(row,0);break;
        case KEY_END: if (ctrl) note.cur=note.len;else go(row,COLS);break;
        case KEY_UP: if (row) go(row-1,col);break;
        case KEY_DOWN: go(row+1,col);break;
        case KEY_PGUP: go(max(0,(int)row-ROWS),col);break;
        case KEY_PGDN: go(row+ROWS,col);break;
        }
        if (!shift) note.anchor=note.cur;
        return;
    }
    if (ctrl) {
        if (code=='a') {note.anchor=0;note.cur=note.len;}
        if ((code=='c' || code=='x') && begin()!=end()) {
            clipboard_write(note.data+begin(),end()-begin());
            if (code=='x') document_replace(begin(),end(),"",0);
        }
        if (code=='v' && *clipboard_read()) {
            const char *s=clipboard_read();
            document_replace(begin(),end(),s,strlen(s));
        }
        if (code=='z' || code=='y') document_history(shift || code=='y');
        if (code=='r') {if (shift) sketch_close();else sketch_run();}
        if (code=='t' || code=='i') filter_note(code=='i');
        if (code==13) compile_note(shift);
        if (code=='s') {if (input.modifiers&SHIFT) save_copy();else save_note();}
        if (code=='n') {if (shift) notes_named(NOTES,true);else new_note();}
        if (code=='d' && *note.name!='@') {
            int idx=fs_find(note.name);
            bool modified=note.modified;
            note.modified=false;
            if (idx<0) new_note();
            else if (!open_file(idx,false)) note.modified=modified;
        }
        return;
    }
    switch(code) {
    case 8: document_replace(begin()==end()?prev_char(note.cur):begin(),end(),"",0);return;
    case KEY_DEL: document_replace(begin(),begin()==end()?next_char(note.cur):end(),"",0);return;
    case 13: document_replace(begin(),end(),"\n",1);return;
    case 9: document_replace(begin(),end(),"    ",4);return;
    }
    char bytes[2];
    int n=typed_char(code,bytes);
    if (n) document_replace(begin(),end(),bytes,n);
}
enum { TAB_X=42,TAB_Y=54,TAB_STEP=180,TAB_VISIBLE=3 };
static unsigned tab_first(void) {
    int start=(int)tab_current()-1;
    return clamp(start,0,max(0,(int)tab_count()-TAB_VISIBLE));
}
static unsigned tab_height(void) {return tab_count()>1?40:0;}
bool notes_in_text(int y) {return y>=66+(int)tab_height() && y<66+ROWS*20;}
static void tabs_draw(int x,int y) {
    unsigned first=tab_first(),current=tab_current(),count=tab_count();
    center(x+22,y+TAB_Y+6,BODY,current?BLUE:EDGE,"←");
    center(x+599,y+TAB_Y+6,BODY,current+1<count?BLUE:EDGE,"→");
    roundbox(x+622,y+TAB_Y,36,31,7,0x263344);
    center(x+640,y+TAB_Y+5,BODY,INK,"×");
    for (unsigned j=0;j<TAB_VISIBLE && first+j<count;j++) {
        int left=x+TAB_X+j*TAB_STEP;
        unsigned i=first+j;
        bool active=i==current;
        roundbox(left,y+TAB_Y,TAB_STEP-6,31,7,active?0x2d4056:0x1b2532);
        if (active) box(left+8,y+TAB_Y+29,TAB_STEP-22,2,AMBER);
        if (tab_dirty(i)) circle(left+10,y+TAB_Y+15,3,AMBER);
        char label[18];
        copystr(label,sizeof(label),tab_name(i));
        if (strlen(tab_name(i))>=sizeof(label)) copystr(label+14,4,"...");
        text(left+16,y+TAB_Y+6,MONO,active?INK:MUTED,label);
    }
}
static void tabs_click(int x) {
    unsigned i=tab_current(),n=tab_count();
    if (x>=622 && x<658) tab_close();
    else if (x<TAB_X) {if (i) tab_select(i-1);}
    else if (x>=TAB_X+TAB_STEP*TAB_VISIBLE) {if (i+1<n) tab_select(i+1);}
    else tab_select(tab_first()+(x-TAB_X)/TAB_STEP);
}
static bool linked(char *name) {
    if (*diagnostic.link.name) {
        copystr(name,FILE_NAME,diagnostic.link.name);
        return true;
    }
    return import_at(name);
}
void notes_draw(int x,int y,int w,int h) {
    if (!*note.name) new_note();
    char buf[192];
    if (sketch_open()) {
        sketch_draw(x+NOTES_WIDTH,y,h);
        w=NOTES_WIDTH;
    }
    if (find_visible()) find_draw(x,y,h);
    else {
        fmt(buf,sizeof(buf),"%s%s",note.name,note.modified?" *":"");
        text(x+20,y+18,MONO,INK,buf);
        button(x+251,y+12,78,"Поиск",false);
        button(x+337,y+12,107,"Пуск NEX",false);
        button(x+452,y+12,88,"Новый",false);
        button(x+548,y+12,111,*note.name=='@'?"Копия":"Сохранить",true);
    }
    unsigned extra=tab_height(),rows=ROWS-extra/20;
    if (extra) tabs_draw(x,y);
    roundbox(x+10,y+56+extra,w-20,340-extra,8,BLACK);
    unsigned col,row=location(&col);
    if (row<note.view) note.view=row;
    if (row>=note.view+rows) note.view=row-rows+1;
    for (unsigned j=note.view;j<note.rows && j<note.view+rows;j++) {
        int px=x+GUTTER,py=y+66+extra+(j-note.view)*20;
        if (j==row) box(x+12,py,w-24,20,0x111d2a);
        if (diagnostic.text[0] && diagnostic.offset>=note.line[j] &&
            (diagnostic.offset<note.line[j+1] || j+1==note.rows))
            box(x+13,py+1,3,18,RED);
        if (!j || note.logical[j]!=note.logical[j-1]) {
            fmt(buf,sizeof(buf),"%u",(unsigned)note.logical[j]);
            text(x+52-text_width(SMALL,buf),py+2,SMALL,j==row?AMBER:MUTED,buf);
        }
        box(x+58,py,1,20,EDGE);
        for (unsigned i=note.line[j];i<note.line[j+1];i=next_char(i),px+=9) {
            if (i>=begin() && i<end()) box(px,py,9,20,0x305379);
            else if (find_visible() && find_marked(i)) box(px,py,9,20,0x684024);
            if (diagnostic.text[0] && i==diagnostic.offset) box(px,py+18,9,2,RED);
            if (note.data[i]=='\n' || note.data[i]=='\r' || note.data[i]=='\t') continue;
            char glyph[5]={0};
            memcpy(glyph,note.data+i,next_char(i)-i);
            text(px,py,MONO,color[i],glyph);
        }
    }
    if (!find_visible()) {
        box(x+GUTTER-1+col*9,y+68+extra+(row-note.view)*20,2,17,AMBER);
        unsigned logical_col=col+1;
        while (row && note.logical[row-1]==note.logical[row]) {logical_col+=COLS;row--;}
        fmt(buf,sizeof(buf),"Строка %u    Столбец %u       %u / 8192 Б",(unsigned)note.logical[row],logical_col,note.len);
        text(x+20,y+406,SMALL,INK,buf);
        char name[FILE_NAME];
        if (linked(name)) {
            fmt(buf,sizeof(buf),"Ctrl+J    Открыть %s",name);
            if (text_width(SMALL,buf)>280) fmt(buf,sizeof(buf),"Ctrl+J    %s",name);
            text(x+376,y+406,SMALL,BLUE,buf);
        } else if (extra) text(x+376,y+406,SMALL,BLUE,"Ctrl+Tab   Вкладки     Ctrl+W   Закрыть");
        else text(x+376,y+406,SMALL,BLUE,"Ctrl+I   Объём       Ctrl+T   Концы строк");
        if (diagnostic.text[0]) {
            text(x+20,y+h-22,SMALL,RED,diagnostic.text);
            return;
        }
        if (*note.name=='@') copystr(buf,sizeof(buf),"Библиотека NEX      Только чтение      Ctrl+Shift+S   Создать копию");
        else if (begin()!=end()) fmt(buf,sizeof(buf),"Выделено %u Б      Ctrl+C   Копия     Ctrl+X   Вырезать     Ctrl+V   Вставить",end()-begin());
        else fmt(buf,sizeof(buf),"Ctrl+S   Запись      Ctrl+Enter   Пуск      Ctrl+H   Замена      Ctrl+G   Строка      %s",input.ru?"РУС":"ENG");
        text(x+20,y+h-22,SMALL,MUTED,buf);
        if (*note.name!='@' && !sketch_open() && begin()==end()) text(x+551,y+h-22,SMALL,BLUE,"Ctrl+R   Проба");
    }
}
void notes_click(int x,int y) {
    if (sketch_open() && x>=NOTES_WIDTH) {sketch_click(x-NOTES_WIDTH,y);return;}
    sketch_blur();
    if (tab_height() && y>=TAB_Y && y<TAB_Y+31) {tabs_click(x);return;}
    if (*note.name!='@' && !sketch_open() && !find_visible() && !diagnostic.text[0] && begin()==end() && x>=542 && y>=425) {
        sketch_run();return;
    }
    if (find_visible()) {
        if (y<56) {find_click(x,y);return;}
        find_close();
    }
    if (y>=12 && y<44) {
        if (x>=18 && x<238) save_copy();
        if (x>=251 && x<329) find_show('f');
        if (x>=337 && x<444) compile_note(input.modifiers&SHIFT);
        if (x>=452 && x<540) new_note();
        if (x>=548 && x<659) {if (*note.name=='@') save_copy();else save_note();}
    }
    int top=66+tab_height();
    if (notes_in_text(y)) {
        go(note.view+(y-top)/20,max(0,(x-GUTTER+4)/9));
        if (!(input.modifiers&SHIFT)) note.anchor=note.cur;
    }
    if (y>=402 && y<425 && x>=375 && x<652) {
        char name[FILE_NAME];
        if (linked(name)) follow();
        else if (!tab_height()) filter_note(x<481);
        else if (x<510) tab_select((tab_current()+1)%tab_count());
        else tab_close();
    }
}
void notes_drag(int x,int y) {
    int top=66+tab_height(),row=y<top?-1:(y-top)/20;
    go(max(0,(int)note.view+row),max(0,(x-GUTTER+4)/9));
    repaint_app(NOTES);
}
/* An example starts as an unsaved document. Never reuse the name of a
 * user's source file or output, including a binary with no source. */
void notes_example(const char *base,const uint8_t *data,unsigned len,unsigned arg) {
    if (!switching()) return;
    if (len>FILE_SIZE || strlen(base)>16) {popup("Не удалось открыть пример");return;}
    char output[FILE_NAME],stem[FILE_NAME];
    for (unsigned n=1;;n++) {
        if (n==1) copystr(stem,sizeof(stem),base);
        else fmt(stem,sizeof(stem),"%s%u",base,n);
        fmt(output,sizeof(output),"%s.elf",stem);
        fmt(note.name,sizeof(note.name),"%s.nex",stem);
        bool claimed=false;
        for (unsigned i=0;i<tab_count();i++) if (i!=tab_current() && same(tab_name(i),note.name)) claimed=true;
        if (!claimed && fs_find(note.name)<0 && fs_find(output)<0) break;
    }
    note.cur=note.view=note.revision=0;
    note.len=len;
    memcpy(note.data,data,len);
    note.data[len]=0;
    document_reset();
    note.argument=arg;
    notes_reflow();
    open_app(NOTES);
}
