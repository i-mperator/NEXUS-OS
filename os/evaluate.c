#include "evaluate.h"
#include "document.h"
#include "filter.h"
#include "quick.h"

enum Intent {NONE,COPY,HEX,BINARY,INSERT,CHAIN};
enum {HISTORY_LEN=8};
static struct {
    uint64_t due;
    uint32_t bits;
    bool valid,from_notes;
    unsigned version,start,stop;
    enum Intent intent;
    char answer[96],hex[12],binary[35];
} calc;
static char history[HISTORY_LEN][QUERY_COLS+1],unfinished[QUERY_COLS+1];
static int count,back;

static void receive(const uint8_t *data,unsigned len) {
    if (!data || len>=sizeof(calc.answer))
        copystr(calc.answer,sizeof(calc.answer),"Не удалось вычислить");
    else {
        memcpy(calc.answer,data,len);
        calc.answer[len]=0;
    }
    calc.valid=parse_argument(calc.answer,&calc.bits);
    if (calc.valid) {
        fmt(calc.hex,sizeof(calc.hex),"0x%08x",calc.bits);
        calc.binary[0]='0';calc.binary[1]='b';
        for (int j=0;j<32;j++) calc.binary[j+2]='0'+((calc.bits>>(31-j))&1);
    } else calc.intent=NONE;
    repaint();
}
static FilterPreview sink={.receive=receive};
void evaluate_cancel(void) {
    if (sink.pid) kill_task(sink.pid);
    calc.due=0;
    calc.intent=NONE;
    calc.answer[0]=0;
    calc.valid=false;
    back=0;
}
void evaluate_schedule(void) {
    evaluate_cancel();
    calc.due=ticks+15;
}
static void set(TextField *q,const char *s) {
    field_set(q,s);
    q->anchor=q->cursor;
    evaluate_schedule();
    repaint();
}
void evaluate_begin(TextField *q,bool selection) {
    evaluate_cancel();
    calc.from_notes=false;
    if (!q) return;
    if (selection && end()>begin()) {
        unsigned n=end()-begin();
        if (n>=QUERY_COLS) {popup("Выдели до 51 знака");set(q,"=");return;}
        char s[QUERY_COLS+1]="=";
        for (unsigned i=0;i<n;i++) {
            char c=note.data[begin()+i];
            if (c=='\t' || c=='\r' || c=='\n') c=' ';
            if (c<32 || c>126) {popup("Выдели выражение с целыми числами");set(q,"=");return;}
            s[i+1]=c;
        }
        calc.from_notes=true;
        calc.version=note.version;
        calc.start=begin();
        calc.stop=end();
        set(q,s);
    } else set(q,"=");
}
static bool selection_valid(void) {
    return calc.from_notes && note.version==calc.version &&
        begin()==calc.start && end()==calc.stop;
}
static void remember(const char *expr) {
    if (count && same(history[0],expr)) return;
    count=min(count+1,HISTORY_LEN);
    for (int i=count-1;i>0;i--) copystr(history[i],sizeof(history[i]),history[i-1]);
    copystr(history[0],sizeof(history[0]),expr);
}
static void accept(TextField *q,enum Intent intent) {
    if (sink.pid || calc.due) {
        if (calc.due) calc.due=ticks;
        calc.intent=intent;
        return;
    }
    if (!calc.valid) return;
    remember(q->text);
    if (intent==CHAIN) {
        char s[20];
        fmt(s,sizeof(s),"=%s",calc.answer);
        set(q,s);
        return;
    }
    if (intent==INSERT) {
        if (!selection_valid()) {popup("Выделение изменилось");return;}
        if (!document_replace(calc.start,calc.stop,calc.answer,strlen(calc.answer))) return;
        quick_close();
        popup("Готово. Ctrl+Z отменит замену");
        return;
    }
    const char *s=intent==HEX?calc.hex:intent==BINARY?calc.binary:calc.answer;
    clipboard_write(s,strlen(s));
    quick_close();
    popup("Ответ скопирован");
}
void evaluate_tick(TextField *q) {
    if (calc.intent && calc.valid) {
        enum Intent intent=calc.intent;
        calc.intent=NONE;
        accept(q,intent);
        return;
    }
    if (!calc.due || ticks<calc.due) return;
    calc.due=0;
    if (!q->text[1]) {calc.intent=NONE;return;}
    if (filter_calculate(&sink,q->text+1)) receive(NULL,0);
}
bool evaluate_key(TextField *q,int code) {
    if (code==KEY_UP || code==KEY_DOWN) {
        if (!count) return true;
        if (!back) copystr(unfinished,sizeof(unfinished),q->text);
        int next=clamp(back+(code==KEY_UP?1:-1),0,count);
        set(q,next?history[next-1]:unfinished);
        back=next;
    } else if (code==13) {
        bool replace=(input.modifiers&CTRL) && calc.from_notes;
        accept(q,replace?INSERT:(input.modifiers&SHIFT)?HEX:COPY);
    } else if (code==9) accept(q,CHAIN);
    else if (code=='c' && (input.modifiers&CTRL) && q->anchor==q->cursor)
        accept(q,COPY);
    else return false;
    return true;
}
static int bit_x(int i) {return 34+i*16+i/4*8;}
void evaluate_click(TextField *q,int x,int y) {
    if (inside((Rect){26,259,178,32},x,y)) {set(q,"=0xff + 3 * (8 - 2)");return;}
    if (!calc.valid) return;
    if (inside((Rect){441,112,169,42},x,y)) accept(q,HEX);
    else if (inside((Rect){458,172,152,28},x,y)) accept(q,BINARY);
    else if (inside((Rect){426,259,184,32},x,y)) accept(q,COPY);
    else if (inside((Rect){214,259,202,32},x,y))
        accept(q,calc.from_notes?INSERT:CHAIN);
    else for (int i=0;i<32;i++) if (inside((Rect){bit_x(i),205,16,30},x,y)) {
        char s[16];
        fmt(s,sizeof(s),"=0x%08x",calc.bits^(1u<<(31-i)));
        remember(q->text);
        set(q,s);
        break;
    }
}
void evaluate_draw(int left,int top,const TextField *q) {
    text(left+27,top+76,TITLE,INK,"Калькулятор NEX");
    text(left+456,top+78,SMALL,MUTED,"i32    /    calc.nex");
    if (calc.valid) {
        text(left+27,top+107,DISPLAY,MINT,calc.answer);
        roundbox(left+441,top+112,169,42,10,EDGE);
        center(left+525,top+122,MONO,INK,calc.hex);
    } else if (!q->text[1]) text(left+27,top+122,BODY,MUTED,"Введи выражение. Например, (7 + 5) * 3");
    else if (calc.answer[0]) text(left+27,top+122,BODY,RED,calc.answer);
    else text(left+27,top+122,BODY,MUTED,"Вычисляю…");
    text(left+27,top+178,SMALL,MUTED,"Биты   ·   нажми на разряд, чтобы изменить его");
    if (calc.valid) text(left+476,top+178,SMALL,BLUE,"Скопировать 0b");
    for (int i=0;i<32;i++) {
        int x=left+bit_x(i);
        bool on=calc.valid && (calc.bits&(1u<<(31-i)));
        Color color=i<8?AMBER:i<16?0xc7a3ff:i<24?BLUE:MINT;
        roundbox(x,top+205,14,30,4,on?color:0x233141);
        if (calc.valid) center(x+7,top+210,MONO,on?BLACK:MUTED,on?"1":"0");
    }
    button(left+26,top+259,178,"Пример",false);
    if (calc.valid) {
        button(left+214,top+259,202,calc.from_notes?"Заменить в тексте":"Только ответ",false);
        button(left+426,top+259,184,"Скопировать",true);
    }
    text(left+27,top+306,SMALL,MUTED,calc.from_notes?
        "Ctrl+Enter   Заменить      Enter   Копировать      ↑ ↓   История":
        "Enter   Копировать      Tab   Продолжить расчёт      ↑ ↓   История");
}
