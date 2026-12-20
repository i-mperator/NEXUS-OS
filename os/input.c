#include "desktop.h"
#include "stage.h"

Input input={.x=WIDTH/2,.y=HEIGHT/2};
static bool wait_input(void) {
    for (int i=0;i<20000;i++) if (!(in8(0x64)&2)) return true;
    return false;
}
static bool send_byte(uint16_t port,uint8_t v) {
    if (!wait_input()) return false;
    out8(port,v);
    return true;
}
static int read_byte(void) {
    for (int i=0;i<20000;i++) if (in8(0x64)&1) return in8(0x60);
    return -1;
}
static bool aux(uint8_t v) {
    return send_byte(0x64,0xd4) && send_byte(0x60,v) && read_byte()==0xfa;
}
void input_init(void) {
    for (int i=0;i<32 && (in8(0x64)&1);i++) in8(0x60);
    if (!send_byte(0x64,0xa8) || !send_byte(0x64,0x20)) return;
    int cfg=read_byte();
    if (cfg<0) return;
    if (!send_byte(0x64,0x60) || !send_byte(0x60,(cfg|64)&~0x33)) return;
    input.mouse=aux(0xf6) && aux(0xf4);
    logf("PS2 mouse=%u\n",(unsigned)input.mouse);
}

static const char normal[128]={
    [2]='1','2','3','4','5','6','7','8','9','0','-','=',
    [16]='q','w','e','r','t','y','u','i','o','p','[',']',
    [30]='a','s','d','f','g','h','j','k','l',';',39,96,0,92,
    [44]='z','x','c','v','b','n','m',',','.','/',[57]=' '
};
static const char shifted[128]={
    [2]='!','@','#','$','%','^','&','*','(',')','_','+',
    [16]='Q','W','E','R','T','Y','U','I','O','P','{','}',
    [30]='A','S','D','F','G','H','J','K','L',':','"','~',0,'|',
    [44]='Z','X','C','V','B','N','M','<','>','?',[57]=' '
};
static const int special[128]={
    [1]=27,[14]=8,[15]=9,[28]=13,[71]=KEY_HOME,[72]=KEY_UP,[73]=KEY_PGUP,
    [75]=KEY_LEFT,[77]=KEY_RIGHT,[79]=KEY_END,[80]=KEY_DOWN,[81]=KEY_PGDN,[83]=KEY_DEL
};
static void keyboard(uint8_t v) {
    static bool extended,caps;
    static uint8_t shifts;
    if (v==0xe0) {extended=true;return;}
    bool ext=extended;extended=false;
    bool up=v&128;
    int code=v&127;
    if (code==42 || code==54) {
        uint8_t bit=code==42?1:2;
        if (!ext) shifts=up?shifts&~bit:shifts|bit;
        input.modifiers=shifts?input.modifiers|SHIFT:input.modifiers&~SHIFT;
        return;
    }
    if (code==29 || code==56) {
        unsigned mask=code==29?CTRL:ALT;
        if (!up && mask==ALT && shifts) input.ru=!input.ru;
        if (up) input.modifiers&=~mask;
        else input.modifiers|=mask;
        repaint();
        return;
    }
    stage_direction(special[code]?special[code]:normal[code],!up);
    if (up) return;
    if (code==58) {caps=!caps;return;}
    if (code==87 || code==88) {desktop_key(KEY_F11+code-87);return;}
    if (code>=59 && code<=68) {desktop_key(KEY_F1+code-59);return;}
    if (special[code]) {desktop_key(special[code]);return;}
    if (ext || !normal[code]) return;
    bool upper=shifts!=0;
    if (caps && normal[code]>='a' && normal[code]<='z') upper=!upper;
    int key=upper?shifted[code]:normal[code];
    if (input.modifiers&CTRL) key=normal[code];
    desktop_key(key);
}
static void pointer(uint8_t v) {
    static unsigned i;
    static uint8_t packet[3];
    if (!i && !(v&8)) return;
    packet[i++]=v;
    if (i<3) return;
    i=0;
    if (packet[0]&0xc0) return;
    int dx=(int)packet[1]-((packet[0]&16)?256:0);
    int dy=(int)packet[2]-((packet[0]&32)?256:0);
    input.x=clamp(input.x+dx,0,WIDTH-1);
    input.y=clamp(input.y-dy,0,HEIGHT-1);
    input.buttons=packet[0]&7;
    desktop_mouse();
}
void input_poll(void) {
    for (int i=0;i<128;i++) {
        uint8_t status=in8(0x64);
        if (!(status&1)) break;
        uint8_t v=in8(0x60);
        if (status&32) pointer(v);
        else keyboard(v);
    }
}
