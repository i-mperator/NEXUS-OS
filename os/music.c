#include "tracks.h"
#include "ambient.h"
#include "editor.h"
#include "settings.h"

Tune tune;
bool playing,playlist;
static Tune backup;
static bool can_undo,follow=true;
static unsigned column,row,page;

const char *music_caption(void) {
    if (*tune.card.name) return same(tune.card.name,CARD_HOME)?"Домой":"Открытка";
    return tune.preset<0?"Мой трек":album[tune.preset].title;
}
const char *music_choice(void) {
    if (*tune.card.name) return card_current(&tune.card)?tune.card.name:"";
    if (tune.revision) return same(tune.path,"orbit.nxm")?"":tune.path;
    if (tune.preset<0) return "";
    if (!tune.preset && !playlist && fs_find("orbit.nxm")<0) return "";
    return album[tune.preset].key;
}
void music_toggle(void) {
    if (!audio_ready()) {popup("Запусти ./nexus --audio для звука");return;}
    playing=!playing;
    if (!playing) audio_pause();
    else if (!audio_resume()) synth_start();
    logf("MUSIC %s bpm=%u\n",playing?"playing":"stopped",tune.score.bpm);
    repaint();
}
bool music_tick(void) {
    static uint64_t next;
    if (!playing || ticks<next) return false;
    next=ticks+8;
    if (playlist) {
        int now=music_meter().preset;
        if (now!=tune.preset && track_preset(&tune,now)) {
            logf("TRACK auto %s\n",album[now].key);
            page=0;
            repaint();
        }
    }
    return true;
}
static void remember(void) {backup=tune;can_undo=true;}
static void restart(void) {
    page=0;
    follow=true;
    if (playing) synth_start();else audio_stop();
    repaint();
}
static bool can_switch(void) {
    if (filename_open(MUSIC)) return false;
    if (!tune.manual) return true;
    console("music: save edits in F8 before replacing the score");
    open_app(MUSIC);
    popup("Сначала сохрани правки в F8");
    return false;
}
static void set_playlist(bool enabled) {
    if (enabled && (tune.preset<0 || tune.modified || tune.revision)) {
        popup("Для альбома выбери встроенный трек");
        return;
    }
    if (playlist==enabled) return;
    playlist=enabled;
    logf("ALBUM %s\n",playlist?"on":"off");
    repaint();
}
static bool preset(int id) {
    Tune next;
    if (!track_preset(&next,id)) return false;
    if (!can_switch()) return false;
    tune=next;
    can_undo=false;
    restart();
    logf("TRACK %s bpm=%u\n",album[id].key,tune.score.bpm);
    return true;
}
void music_skip(int direction) {
    int id=tune.preset<0?(direction<0?0:TRACKS-1):tune.preset;
    for (int i=0;i<TRACKS;i++) {
        id=(id+direction+TRACKS)%TRACKS;
        if (album[id].score.bars) {preset(id);return;}
    }
}
static const char *save_to(const char *name,bool copy) {
    const char *error=track_save(&tune,name,copy);
    if (error) return error;
    playlist=can_undo=false;
    char line[112];
    fmt(line,sizeof(line),"%s    %s",fs_mode()==FS_DISK?"Мелодия сохранена":"Мелодия в RAM",tune.path);
    popup(line);
    return NULL;
}
static void save(void) {
    const char *why=save_to(tune.path,false);
    if (why) popup(why);
}
static const char *save_named(const char *name) {return save_to(name,true);}
static void save_copy(void) {
    set_playlist(false);
    char name[FILE_NAME];
    unsigned i=0;
    do {fmt(name,sizeof(name),"song%u.nxm",++i);} while (fs_find(name)>=0);
    filename_begin(MUSIC,"Сохранить мелодию .nxm",name,save_named);
}
static bool load(const char *name) {
    Tune next;
    if (!track_file(&next,name)) return false;
    remember();
    tune=next;
    playlist=false;
    restart();
    logf("MUSIC loaded bpm=%u r%u bars=%u file=%s\n",tune.score.bpm,tune.revision,tune.score.bars,tune.path);
    return true;
}
bool music_file(const char *name) {
    if (!track_extension(name)) return false;
    if (!can_switch()) return true;
    if (!load(name)) return false;
    open_app(MUSIC);
    return true;
}
bool music_is_card(const CardRef *source) {
    return *source->name && !tune.modified && same(tune.card.name,source->name) &&
        tune.card.revision==source->revision && tune.card.stamp==source->stamp;
}
bool music_card(const CardRef *source,const Score *score,bool wallpaper) {
    if (!can_switch()) return false;
    if (!card_current(source)) {popup("Открытка изменилась. Открой её снова");return false;}
    if (wallpaper && !ambient_start(source->name)) return false;
    if (!music_is_card(source)) {
        remember();
        playlist=false;
        tune=(Tune){.score=*score,.preset=-1,.card=*source};
        track_fresh(&tune);
        column=row=0;
        restart();
        logf("TRACK card=%s bpm=%u bars=%u\n",source->name,score->bpm,score->bars);
    } else if (playing && !wallpaper) {
        music_toggle();
        return true;
    }
    if (!playing && audio_ready()) music_toggle();
    else if (!audio_ready()) {
        if (!wallpaper) open_app(MUSIC);
        popup("Партитура в F8. Для звука запусти ./nexus --audio");
    }
    return true;
}
void music_phrase(const uint8_t *steps) {
    if (!can_switch()) return;
    remember();
    playlist=false;
    tune=(Tune){.score={.bpm=backup.score.bpm,.bars=1},.preset=-1,.modified=true,.manual=true};
    memcpy(tune.score.pattern,steps,COLUMNS);
    track_fresh(&tune);
    column=row=0;
    restart();
    open_app(MUSIC);
    logf("MUSIC take %s bpm=%u\n",tune.path,tune.score.bpm);
    popup("Такт в F8     Ctrl+S   Сохранить     Ctrl+Z   Вернуться");
}
bool music_receive(const uint8_t *notes,unsigned tempo,const char *program) {
    if (!can_switch()) return false;
    remember();
    playlist=false;
    char key[FILE_NAME];
    copystr(key,sizeof(key),program);
    size_t n=strlen(key);
    if (n>4 && (same(key+n-4,".nex") || same(key+n-4,".elf"))) key[n-4]=0;
    else copystr(key,sizeof(key),"score");
    tune.preset=track_id(key);
    tune.card=(CardRef){0};
    fmt(tune.path,sizeof(tune.path),"%s.nxm",key);
    if (!same(tune.path,backup.path)) tune.revision=0;
    tune.score.bpm=(tempo>=60 && tempo<=180)?tempo:104;
    tune.score.bars=BARS;
    memcpy(tune.score.pattern,notes,SCORE_STEPS);
    tune.modified=true;
    if (tune.preset>=0) {
        const Score *original=&album[tune.preset].score;
        if (!original->bars) tune.preset=-1;
        else if (original->bpm==tune.score.bpm && !tune.revision) {
            unsigned i=0;
            while (i<SCORE_STEPS && original->pattern[i]==notes[i]) i++;
            tune.modified=i!=SCORE_STEPS;
        }
    }
    restart();
    print("score %u steps  bpm %u",SCORE_STEPS,tune.score.bpm);
    open_app(MUSIC);
    return true;
}
void music_init(void) {
    tracks_init();
    track_preset(&tune,0);
    if (*preferences.track) {
        int id=track_id(preferences.track);
        if (id>=0 && track_preset(&tune,id)) playlist=preferences.cycle;
        else if (!load(preferences.track)) popup("Музыкальный файл недоступен. Играет «Орбита»");
    } else if (!load("orbit.nxm") && fs_find("orbit.nxm")>=0) popup("Не удалось прочитать orbit.nxm");
    can_undo=false;
    logf("TRACK boot %s album=%u\n",tune.path,(unsigned)playlist);
}
static void select_page(int n) {
    follow=false;
    page=(n+(int)tune.score.bars)%(int)tune.score.bars;
}
void music_key(int code) {
    switch (code) {
        case KEY_UP: row=(row+7)%NOTES_N;return;
        case KEY_DOWN: row=(row+1)%NOTES_N;return;
        case KEY_LEFT: column=(column+15)%COLUMNS;return;
        case KEY_RIGHT: column=(column+1)%COLUMNS;return;
        case KEY_PGUP: select_page((int)page-1);return;
        case KEY_PGDN: select_page((int)page+1);return;
        case 'f': follow=!follow;return;
        case KEY_HOME: restart();return;
        case 32: music_toggle();return;
        case 's': if (input.modifiers&SHIFT) save_copy();else save();return;
        case 'l': if (!load(tune.path)) popup("Нет сохранённой мелодии");return;
        case '[': music_skip(-1);return;
        case ']': music_skip(1);return;
        case 'a': set_playlist(!playlist);return;
        case 'h': library_harp();return;
        case 'v': ambient_start("pulse");show_desktop();return;
        case '1': case '2': case '3': preset(code-'1');return;
        case 'z':
            if (can_undo) {
                Tune old=backup;
                remember();
                tune=old;
                playlist=false;
                restart();
                logf("MUSIC restored %s\n",tune.path);
            }
            return;
        case 13:
            remember();
            follow=false;
            tune.score.pattern[page*COLUMNS+column]^=1u<<row;
            break;
        case 'p': remember();playlist=false;tune.score=album[tune.preset<0?0:tune.preset].score;restart();break;
        case 'c':
            remember();
            playlist=false;
            tune.score.bars=1;
            memset(tune.score.pattern,0,sizeof(tune.score.pattern));
            restart();
            break;
        case 'd':
            if (tune.score.bars==BARS) {popup("Не больше 16 тактов");return;}
            remember();
            memcpy(tune.score.pattern+tune.score.bars*COLUMNS,tune.score.pattern+page*COLUMNS,COLUMNS);
            tune.score.bars++;
            select_page(tune.score.bars-1);
            break;
        case '-': remember();tune.score.bpm=max(60,(int)tune.score.bpm-4);break;
        case '=': case '+': remember();tune.score.bpm=min(180,tune.score.bpm+4);break;
        default: return;
    }
    playlist=false;
    tune.modified=tune.manual=true;
}
enum { GX=72,GY=110,CW=40,CH=34 };
void music_click(int x,int y) {
    if (y>=18 && y<50) {
        if (x>=320 && x<359) music_key('-');
        if (x>=476 && x<515) music_key('+');
        if (x>=542 && x<716) music_key(32);
    }
    if (x>=GX && x<GX+CW*COLUMNS && y>=GY && y<GY+CH*NOTES_N) {
        column=(x-GX)/CW;
        row=(y-GY)/CH;
        music_key(13);
    }
    if (y>=407 && y<439) {
        if (x>=24 && x<123) music_key('c');
        if (x>=131 && x<222) music_key('p');
        if (x>=238 && x<278) music_key(KEY_PGUP);
        if (x>=286 && x<383) music_key('f');
        if (x>=391 && x<431) music_key(KEY_PGDN);
        if (x>=449 && x<566) music_key('l');
        if (x>=575 && x<716) music_key('s');
    }
    if (y>=454 && y<486) {
        for (int i=0;i<TRACKS;i++) if (x>=24+i*100 && x<116+i*100) preset(i);
        if (x>=332 && x<444) music_key('a');
        if (x>=452 && x<543) music_key('h');
        if (x>=551 && x<716) save_copy();
    }
}
void music_draw(int x,int y,int w,int h) {
    static const char *keys[]={"E5","D5","B4","A4","G4","E4","D4","G3"};
    static const Color tones[]={0xffaa78,0xffcb85,0xf5df96,0x79e8bc,
                               0x54d9d3,0x79c4ff,0xa6a7ff,0xd4a5f5};
    Meter meter=music_meter();
    if (follow && playing) page=meter.position/COLUMNS;
    char buf[64];
    text(x+24,y+12,TITLE,INK,music_caption());
    fmt(buf,sizeof(buf),"%s%s",tune.path,tune.modified?"  *":"");
    text(x+24,y+39,SMALL,MUTED,buf);
    for (int i=0;i<8;i++) {
        int height=playing?meter.level[i]+4:6;
        roundbox(x+216+i*9,y+49-height,5,height,2,playing?tones[i]:EDGE);
    }
    button(x+320,y+18,39,"-",false);
    fmt(buf,sizeof(buf),"%u BPM",tune.score.bpm);
    center(x+418,y+24,MONO,INK,buf);
    button(x+476,y+18,39,"+",false);
    button(x+542,y+18,174,playing?"Пауза":audio_paused()?"Продолжить":"Играть",true);
    box(x+24,y+69,w-48,1,EDGE);
    if (playing || audio_paused()) box(x+24,y+68,(w-48)*(meter.position+1)/(tune.score.bars*COLUMNS),3,MINT);
    for (unsigned i=0;i<NOTES_N;i++)
        text(x+28,y+GY+i*CH+6,MONO,tones[i],keys[i]);
    for (unsigned j=0;j<COLUMNS;j++) {
        int cx=x+GX+j*CW;
        bool active=(playing || audio_paused()) && meter.position==page*COLUMNS+j;
        fmt(buf,sizeof(buf),"%02u",j+1);
        center(cx+CW/2,y+82,SMALL,active?AMBER:j%4?MUTED:INK,buf);
        if (active) roundbox(cx+2,y+102,CW-4,3,1,AMBER);
        for (unsigned i=0;i<NOTES_N;i++) {
            int cy=y+GY+i*CH;
            bool on=tune.score.pattern[page*COLUMNS+j]&(1u<<i);
            Color base=on?tones[i]:j%4?0x202c3b:0x2a394b;
            if (column==j && row==i) roundbox(cx,cy,CW,CH,8,INK);
            roundbox(cx+2,cy+2,CW-4,CH-4,6,active?blend(base,INK,on?100:52):base);
            if (on) roundbox(cx+13,cy+16,14,2,1,blend(base,BLACK,112));
        }
    }
    box(x+24,y+391,w-48,1,EDGE);
    button(x+24,y+407,99,"Очистить",false);
    button(x+131,y+407,91,"Пример",false);
    button(x+238,y+407,40,"←",false);
    fmt(buf,sizeof(buf),"%02u / %02u",page+1,tune.score.bars);
    button(x+286,y+407,97,buf,follow && playing);
    button(x+391,y+407,40,"→",false);
    button(x+449,y+407,117,"Загрузить",false);
    button(x+575,y+407,141,"Сохранить",true);
    for (int id=0;id<TRACKS;id++)
        button(x+24+100*id,y+454,92,album[id].title,tune.preset==id);
    button(x+332,y+454,112,"Альбом",playlist);
    button(x+452,y+454,91,"Арфа",false);
    button(x+551,y+454,165,"Создать копию",false);
    text(x+25,y+h-30,SMALL,MUTED,"1 / 2 / 3   Трек    A   Альбом    V   Пульс    H   Арфа    PgUp / PgDn   Такт    Z   Отмена");
    const char *msg=audio_ready()?"AC97    48 кГц":"Звук   ./nexus --audio";
    text(x+w-27-text_width(SMALL,msg),y+h-30,SMALL,audio_ready()?MINT:AMBER,msg);
}

bool music_command(const char *cmd,const char *args) {
    if (!same(cmd,"music")) return false;
    if (same(args,"queue")) {
        print("target %u  queued %u  block 20 ms  underruns %u",
              audio_target(),audio_queued(),audio_underruns());
        return true;
    }
    if (same(args,"now")) {
        unsigned pos=music_meter().position;
        print("position %u  bar %u  %s",pos,pos/COLUMNS+1,
              playing?"playing":audio_paused()?"paused":"stopped");
        print("track %s  album %s",*tune.card.name?tune.card.name:tune.path,playlist?"on":"off");
        return true;
    } else if (same(args,"restart")) restart();
    else if (same(args,"list")) {
        for (int i=0;i<TRACKS;i++) if (album[i].score.bars)
            print("music use %s  %u BPM",album[i].key,album[i].score.bpm);
        console("music use haven  90 BPM");
        for (unsigned i=0;i<FILE_COUNT;i++) if (fs_info(i) &&
            (track_extension(fs_info(i)->name) || card_extension(fs_info(i)->name)))
            print("music use %s",fs_info(i)->name);
        return true;
    } else if (starts(args,"use ")) {
        const char *name=args+4;
        int id=track_id(name);
        if (id>=0) preset(id);
        else if (can_switch() && !load(name)) console("no such score");
    } else if (same(args,"next")) music_skip(1);
    else if (same(args,"prev")) music_skip(-1);
    else if (same(args,"album")) set_playlist(true);
    else if (same(args,"repeat")) set_playlist(false);
    else if (same(args,"on") || same(args,"off")) {
        if (!audio_ready()) {console("AC97 offline, use ./nexus --audio");return true;}
        if (playing!=same(args,"on")) music_toggle();
    } else if (*args) {
        unsigned n;
        if (!decimal(args,&n) || n>100) {console("usage: music [on|off|0..100]");return true;}
        music_volume(n);
        repaint();
    }
    print("music %s  volume %u  bpm %u  underruns %u",!audio_ready()?"offline":playing?"on":"off",
          (unsigned)music_level(),tune.score.bpm,audio_underruns());
    return true;
}
