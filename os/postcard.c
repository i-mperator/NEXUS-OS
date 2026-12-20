#include "card.h"
#include "tracks.h"
#include "editor.h"
#include "art.h"
#include "stage.h"

/* The window owns a snapshot. Neither a later stroke nor a change in
 * the album or the filesystem can change what the user is sending. */
static struct {
    uint8_t art[ART_BYTES];
    Score score;
    CardRef source;
    TextField field;
    char caption[CAPTION_BYTES+1];
    bool visible,editing;
    unsigned frame,step;
} letter;

_Static_assert(sizeof(letter.field.text)>=sizeof(letter.caption),"caption field");
bool card_visible(void) {return letter.visible;}
static bool available(void) {
    if (!letter.editing || same(letter.field.text,letter.caption)) return true;
    open_app(FILES);
    popup("Закончи подпись    Ctrl+S   Сохранить    Esc   Отменить");
    return false;
}
bool card_return(void) {
    if (!available()) return false;
    letter.visible=false;
    letter.editing=false;
    repaint_app(FILES);
    return true;
}
static void display(void) {
    letter.visible=true;
    letter.frame=letter.step=0;
    if (filename_open(FILES)) filename_cancel();
    open_app(FILES);
}
void card_compose(const uint8_t *art) {
    if (!art_valid(art,ART_BYTES)) {popup("Сначала открой рисунок в «Витраже»");return;}
    if (!available()) return;
    letter.source=(CardRef){0};
    letter.score=tune.score;
    memcpy(letter.art,art,ART_BYTES);
    *letter.caption=0;
    field_set(&letter.field,"");
    letter.editing=true;
    display();
    logf("CARD compose bpm=%u bars=%u\n",letter.score.bpm,letter.score.bars);
}
bool card_open(const char *name) {
    CardView view;
    if (!card_read(name,&view)) {
        logf("CARD invalid %s\n",name);
        popup("Не удалось прочитать открытку NXV1");
        return false;
    }
    if (desktop_ready()) {
        if (!available()) return false;
        letter.source=view.source;
        letter.score=view.score;
        memcpy(letter.art,view.art,ART_BYTES);
        copystr(letter.caption,sizeof(letter.caption),view.caption);
        letter.editing=false;
        display();
    }
    logf("CARD open=%s bpm=%u bars=%u caption=%u\n",name,view.score.bpm,view.score.bars,
        (unsigned)strlen(view.caption));
    return true;
}
static void store(void) {
    const char *caption=letter.editing?letter.field.text:letter.caption;
    const char *error=card_save(letter.art,&letter.score,caption,&letter.source);
    if (error) {popup(error);return;}
    if (letter.editing) copystr(letter.caption,sizeof(letter.caption),caption);
    letter.editing=false;
    char msg[100];
    fmt(msg,sizeof(msg),fs_mode()==FS_DISK?"Открытка сохранена   %s":"В памяти до перезапуска   %s",
        letter.source.name);
    popup(msg);
}
void card_keypress(int code) {
    if (code==27) {
        if (letter.editing && *letter.source.name) letter.editing=false;
        else {
            bool stage=letter.editing && visible(STAGE);
            int file=fs_find(letter.source.name);
            letter.editing=false;
            card_return();
            if (stage) open_app(STAGE);
            else if (file>=0 && card_extension(letter.source.name)) files_reveal(file);
        }
        repaint_app(FILES);
        return;
    }
    if (letter.editing) {
        if (code==13 || ((input.modifiers&CTRL) && code=='s')) store();
        else field_edit(&letter.field,code,CAPTION_LENGTH,false);
        return;
    }
    if (code=='s') {store();return;}
    if (code=='r') {
        field_set(&letter.field,letter.caption);
        letter.editing=true;
        return;
    }
    if (code!='b' && code!='e' && code!=13 && code!=32) return;
    if (!card_current(&letter.source)) {
        popup("Файл изменился. Клавиша S сохранит открытку отдельно");
        return;
    }
    if (code=='e') {
        int pid=art_launch(letter.source.name);
        if (pid>0) stage_expect(pid);
    } else if (music_card(&letter.source,&letter.score,code=='b') && code=='b') {
        card_return();
        show_desktop();
    }
}
static const struct {int x,w,key;const char *name;} actions[]={
    {20,123,13,"Слушать"},{151,100,'b',"На фон"},{259,111,'e',"Рисовать"},
    {378,104,'r',"Подпись"},{490,94,'s',"Копия"}
};
void card_click(int x,int y) {
    if (inside((Rect){492,12,92,32},x,y)) {card_keypress(27);return;}
    if (letter.editing) {
        if (inside((Rect){20,308,564,34},x,y)) field_click(&letter.field,x-20);
        if (inside((Rect){400,355,184,32},x,y)) store();
    } else {
        for (unsigned i=0;i<COUNT(actions);i++)
            if (inside((Rect){actions[i].x,355,actions[i].w,32},x,y)) card_keypress(actions[i].key);
    }
}
void card_tick(void) {
    bool listen=music_is_card(&letter.source) && playing;
    unsigned step=listen?music_meter().position:0;
    unsigned mode=letter.art[7];
    unsigned frame=listen && !mode?(step/4)%4:(unsigned)(ticks/(mode==2?9:18))%4;
    if (frame!=letter.frame || step!=letter.step) {
        letter.frame=frame;
        letter.step=step;
        repaint_app(FILES);
    }
}
static void preview(int x,int y) {
    Color colors[INK_COUNT];
    memcpy(colors,letter.art+8,sizeof(colors));
    const uint8_t *indices=letter.art+ART_DATA+ART_W*ART_H*letter.frame;
    for (unsigned v=0;v<ART_H;v++) for (unsigned u=0;u<ART_W;u++)
        box(x+u*10,y+v*10,10,10,colors[*indices++]);
}
static void notation(int x,int y,bool active) {
    char buf[64];
    unsigned bar=letter.step/COLUMNS;
    fmt(buf,sizeof(buf),"%u BPM",letter.score.bpm);
    text(x,y,MONO,MINT,buf);
    fmt(buf,sizeof(buf),"Такт %u / %u",bar+1,letter.score.bars);
    text(x+208-text_width(SMALL,buf),y+1,SMALL,MUTED,buf);
    for (unsigned i=0;i<COLUMNS;i++) {
        uint8_t chord=letter.score.pattern[bar*COLUMNS+i];
        bool now=active && i==letter.step%COLUMNS;
        for (unsigned j=0;j<NOTES_N;j++) {
            bool note=chord&(1u<<j);
            Color c=now?(note?0xffefb7:0x724736):note?MINT:i%4?0x2a394b:0x364c63;
            roundbox(x+i*13,y+33+j*11,11,8,2,c);
        }
    }
    for (unsigned i=0;i<ART_FRAMES;i++) {
        int px=x+i*53;
        bool current=i==letter.frame;
        roundbox(px,y+150,47,5,2,current?AMBER:EDGE);
        fmt(buf,sizeof(buf),"%u",i+1);
        center(px+23,y+161,SMALL,current?AMBER:MUTED,buf);
    }
    const char *label=letter.art[7]==1?"0,18 с":letter.art[7]==2?"0,09 с":"В такт";
    text(x,y+211,SMALL,MUTED,"4 кадра   ·   32 × 24");
    text(x+208-text_width(SMALL,label),y+211,SMALL,AMBER,label);
}
void card_draw(int x,int y,int w,int h) {
    bool active=playing && music_is_card(&letter.source);
    const char *title=letter.editing?"Подпиши открытку":
        same(letter.source.name,CARD_HOME)?"Домой":letter.source.name;
    text(x+20,y+16,TITLE,INK,title);
    button(x+492,y+12,92,letter.editing?"Отмена":"Назад",false);
    roundbox(x+16,y+50,328,248,6,EDGE);
    preview(x+20,y+54);
    notation(x+372,y+59,active);
    if (letter.editing) {
        field_draw(&letter.field,x+20,y+308,564,true);
        text(x+21,y+361,BODY,INK,"До 48 знаков");
        button(x+400,y+355,184,"Сохранить копию",true);
        text(x+21,y+h-28,SMALL,MUTED,"Ctrl+Пробел   Язык      Enter   Записать новый файл      Esc   Отмена");
    } else {
        center(x+w/2,y+314,MONO,0xffefd7,letter.caption);
        for (unsigned i=0;i<COUNT(actions);i++)
            button(x+actions[i].x,y+355,actions[i].w,
                i==0?(active?"Пауза":audio_ready()?"Слушать":"В F8"):actions[i].name,i==0);
        text(x+20,y+h-28,SMALL,MUTED,"Enter   Музыка     B   Фон     E   Витраж     R   Подпись     S   Копия     Esc   Назад");
    }
}
