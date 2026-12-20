#include "settings.h"
#include "ambient.h"
#include "ui.h"
#include "tracks.h"
#include "fs.h"
#include "art.h"
#include "clock.h"

Preferences preferences={.autoplay=1,.volume=40,.meters=1};
static const char name[]="desktop.cfg";
static unsigned revision;
static bool decode(int idx,Preferences *value) {
    unsigned size=fs_info(idx)->size;
    char data[96],token[12];
    if (size>=sizeof(data)) return false;
    memcpy(data,fs_data(idx),size);
    data[size]=0;
    if (strlen(data)!=size) return false;
    const char *s=data;
    if (!next_word(&s,token,sizeof(token))) return false;
    bool clock=same(token,"NXP4");
    bool live=clock || same(token,"NXP3");
    bool extra=live || same(token,"NXP2");
    if (!extra && !same(token,"NXP1")) return false;
    unsigned *fields[]={&value->theme,&value->ru,&value->autoplay,&value->volume,&value->meters};
    for (unsigned i=0;i<COUNT(fields);i++) {
        if (!next_word(&s,token,sizeof(token)) || !decimal(token,fields[i])) return false;
        if (*fields[i]>(i==3?100u:1u)) return false;
    }
    if (extra) {
        if (!next_word(&s,value->track,sizeof(value->track)) || !fs_name_valid(value->track) ||
            !next_word(&s,token,sizeof(token)) || !decimal(token,&value->cycle) || value->cycle>1)
            return false;
        if (clock && same(value->track,"-")) {
            if (value->cycle) return false;
            *value->track=0;
        } else if (track_id(value->track)<0 && (value->cycle ||
                   (!track_extension(value->track) && !card_key(value->track)))) return false;
    }
    if (live) {
        if (!next_word(&s,value->wallpaper,sizeof(value->wallpaper))) return false;
        if (clock && same(value->wallpaper,"-")) *value->wallpaper=0;
        else if (!ambient_valid(value->wallpaper)) return false;
    }
    if (clock) {
        if (!next_word(&s,token,sizeof(token)) || !decimal(token,&value->clock_x) ||
            !next_word(&s,token,sizeof(token)) || !decimal(token,&value->clock_y)) return false;
        if (!value->clock_x && !value->clock_y) value->clock_mode=CLOCK_HIDDEN;
        else if (clock_allowed(value->clock_x,value->clock_y)) value->clock_mode=CLOCK_FIXED;
        else return false;
    }
    return !*s;
}
void settings_read(void) {
    int idx=fs_find(name);
    if (idx>=0) {
        Preferences proposed={0};
        if (decode(idx,&proposed)) {
            preferences=proposed;
            revision=fs_info(idx)->revision;
        } else logf("PREFS invalid desktop.cfg, using defaults\n");
    }
    input.ru=preferences.ru;
    music_volume(preferences.volume);
    logf("PREFS theme=%u ru=%u autoplay=%u meters=%u\n",preferences.theme,preferences.ru,
         preferences.autoplay,preferences.meters);
}
void settings_save(void) {
    int idx=fs_find(name);
    if ((idx>=0 && (!revision || fs_info(idx)->revision!=revision)) || (idx<0 && revision)) {
        popup("Файл desktop.cfg занят. Настройки не записаны");return;
    }
    char data[96];
    const char *wallpaper=ambient_choice(),*selected=music_choice();
    if (*tune.card.name && (!card_current(&tune.card) || tune.modified)) {
        popup("Открытка изменилась. Сохрани мелодию в F8");
        return;
    }
    if (*wallpaper && !*selected) selected=tune.revision?tune.path:"orbit";
    bool clock=preferences.clock_mode!=CLOCK_AUTO;
    int len=fmt(data,sizeof(data),"NXP%u %u %u %u %u %u",clock?4u:*wallpaper?3u:*selected?2u:1u,
        current_theme(),(unsigned)input.ru,preferences.autoplay,(unsigned)music_level(),preferences.meters);
    if (clock || *selected) len+=fmt(data+len,sizeof(data)-len," %s %u",*selected?selected:"-",(unsigned)playlist);
    if (clock || *wallpaper) len+=fmt(data+len,sizeof(data)-len," %s",*wallpaper?wallpaper:"-");
    if (clock) {
        bool hidden=preferences.clock_mode==CLOCK_HIDDEN;
        fmt(data+len,sizeof(data)-len," %u %u",hidden?0u:preferences.clock_x,hidden?0u:preferences.clock_y);
    }
    const char *error=fs_write(name,data,strlen(data));
    if (error) {popup(error);return;}
    revision=fs_info(fs_find(name))->revision;
    if (ambient_active() && !*wallpaper) popup("Своя сцена останется фоном до перезапуска");
    else popup(fs_mode()==FS_DISK?"Настройки сохранены в Home":"Сохранено в памяти до перезапуска");
}
void settings_draw(int x,int y,int w) {
    text(x+24,y+18,TITLE,INK,"Фон рабочего стола");
    bool live=ambient_active();
    bool pulse=same(ambient_choice(),"pulse");
    if (live && !pulse) text(x+290,y+23,SMALL,MINT,
        card_key(ambient_choice())?"Открытка":
        art_extension(ambient_choice()) || same(ambient_choice(),"glass")?"Витраж":"На фоне сцена");
    button(x+24,y+52,132,"Рассвет",!live && !current_theme());
    button(x+164,y+52,132,"Сияние",!live && current_theme());
    button(x+304,y+52,132,"Пульс",pulse);
    text(x+24,y+103,TITLE,INK,"Язык ввода");
    button(x+24,y+137,96,"English",!input.ru);
    button(x+128,y+137,96,"Русский",input.ru);
    text(x+236,y+103,TITLE,INK,"Часы");
    if (preferences.clock_mode==CLOCK_FIXED) {
        char position[22];
        fmt(position,sizeof(position),"%u × %u",preferences.clock_x,preferences.clock_y);
        text(x+435-text_width(SMALL,position),y+105,SMALL,MINT,position);
    } else text(x+327,y+105,SMALL,MUTED,"Shift + стрелки");
    button(x+236,y+137,96,"Авто",preferences.clock_mode==CLOCK_AUTO);
    button(x+340,y+137,96,"Скрыть",preferences.clock_mode==CLOCK_HIDDEN);
    box(x+24,y+191,w-48,1,EDGE);
    text(x+24,y+210,TITLE,INK,"Музыка рабочего стола");
    button(x+24,y+246,200,"При запуске",preferences.autoplay);
    button(x+236,y+246,200,"Индикаторы",preferences.meters);
    text(x+24,y+305,BODY,MUTED,"Громкость");
    int offset=music_level()*220/100;
    roundbox(x+141,y+312,220,6,3,EDGE);
    if (offset>0) roundbox(x+141,y+312,max(6,offset),6,3,AMBER);
    circle(x+141+offset,y+315,7,INK);
    char buf[12];
    fmt(buf,sizeof(buf),"%u%%",(unsigned)music_level());
    text(x+388,y+305,MONO,INK,buf);
    text(x+24,y+352,SMALL,MUTED,audio_ready()?"F9   Звук / пауза        F10   Тише        F11   Громче":
         "Звук отключён. Для включения запусти ./nexus --audio");
    box(x+24,y+391,w-48,1,EDGE);
    const char *song=music_choice();
    if (!*song) song=tune.revision?tune.path:"orbit";
    int id=track_id(song);
    text(x+24,y+410,SMALL,MUTED,playlist?"Весь альбом с трека":"Первый трек");
    text(x+24,y+432,SMALL,INK,id>=0?album[id].title:same(song,CARD_HOME)?"Домой":song);
    button(x+236,y+414,200,"Запомнить",true);
}
void settings_click(int x,int y) {
    if (y>=52 && y<84) {
        if (x>=24 && x<156) background(0);
        if (x>=164 && x<296) background(1);
        if (x>=304 && x<436) ambient_start("pulse");
    }
    if (y>=137 && y<169) {
        if (x>=24 && x<120) input.ru=false;
        if (x>=128 && x<224) input.ru=true;
        if (x>=236 && x<332) preferences.clock_mode=CLOCK_AUTO;
        if (x>=340 && x<436) settings_key('c');
        repaint();
    }
    if ((x>=24 && x<224) || (x>=236 && x<436)) {
        bool right=x>=236;
        if (y>=246 && y<278) {
            if (right) preferences.meters^=1;else preferences.autoplay^=1;
        }
        if (right && y>=414 && y<446) settings_save();
    }
    if (x>=132 && x<=370 && y>=299 && y<332) music_volume(((x-141)*100+110)/220);
}
void settings_key(int key) {
    if ((input.modifiers&SHIFT) && key>=KEY_LEFT && key<=KEY_DOWN) {
        clock_nudge(24*((key==KEY_RIGHT)-(key==KEY_LEFT)),
                    24*((key==KEY_DOWN)-(key==KEY_UP)));
        return;
    }
    if (key=='0') preferences.clock_mode=CLOCK_AUTO;
    if (key=='c') preferences.clock_mode=preferences.clock_mode==CLOCK_HIDDEN?CLOCK_AUTO:CLOCK_HIDDEN;
    if (key=='v') ambient_start("pulse");
    if (key==KEY_LEFT || key==KEY_RIGHT) background(key==KEY_RIGHT);
    if (key=='s' || key==13) settings_save();
    if (key=='a') preferences.autoplay^=1;
    if (key=='m') preferences.meters^=1;
    if (key=='r') input.ru=!input.ru;
    repaint();
}
