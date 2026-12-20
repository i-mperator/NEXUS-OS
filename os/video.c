#include "rom.h"
#include "video.h"

static volatile Color *video;
static const uint32_t *font_data;
Color *surface;
static int left,top,right,bottom;
static const Span *cover;
void video_cover(const Span *spans) {cover=spans;}
static uint32_t pci(unsigned slot,unsigned offset) {
    out32(0xcf8,0x80000000u|(slot<<11)|offset);
    return in32(0xcfc);
}
static void vga(unsigned index,unsigned value) {
    out16(0x1ce,index);
    out16(0x1cf,value);
}
bool video_init(void) {
    for (unsigned slot=0;slot<32;slot++) {
        if (pci(slot,0)!=0x11111234) continue;
        uint32_t addr=pci(slot,16)&~15u;
        if (addr<0xc0000000 || addr>0xffc00000) break;
        font_data=rom_open(rom_find(ROM_DATA,"atlas.bin"));
        if (!font_data) {logf("VIDEO missing font, serial only\n");return false;}
        video=(volatile Color *)(uintptr_t)addr;
        surface=pages(SCREEN_BYTES/PAGE);
        if (!surface) return false;
        vga(4,0);vga(1,WIDTH);vga(2,HEIGHT);vga(3,32);vga(4,0x41);
        unclip();
        logf("VIDEO %ux%ux32 at %08x\n",WIDTH,HEIGHT,addr);
        return true;
    }
    logf("VIDEO serial only\n");
    return false;
}
bool clip(Rect r) {
    left=max(0,r.x);top=max(0,r.y);
    right=min(WIDTH,r.x+r.w);bottom=min(HEIGHT,r.y+r.h);
    if (cover) {
        int x0=right,x1=left,y0=bottom,y1=top;
        for (int y=top;y<bottom;y++) {
            Span c=cover[y];
            int l=c.left<=left?max(left,c.right):left;
            int end=c.right>=right?min(right,c.left):right;
            if (l>=end) continue;
            x0=min(l,x0);x1=max(end,x1);
            y0=min(y,y0);y1=y+1;
        }
        left=x0;right=x1;top=y0;bottom=y1;
    }
    return left<right && top<bottom;
}
void unclip(void) {left=top=0;right=WIDTH;bottom=HEIGHT;}
void present(Rect r) {
    int l=max(r.x,0),end=min(r.x+r.w,WIDTH);
    if (!video || l>=end) return;
    for (int y=max(0,r.y);y<min(r.y+r.h,HEIGHT);y++) {
        volatile Color *d=video+y*WIDTH+l;
        Color *src=surface+y*WIDTH+l;
        size_t n=(end-l)/2;
        __asm__ volatile ("rep movsq":"+S"(src),"+D"(d),"+c"(n)::"memory");
        if ((end-l)&1) *d=*src;
    }
}
Color blend(Color bg,Color fg,unsigned a) {
    if (a>=255) return fg;
    unsigned b=256-a;
    unsigned rb=((fg&0xff00ff)*a+(bg&0xff00ff)*b)>>8;
    unsigned g=((fg&0xff00)*a+(bg&0xff00)*b)>>8;
    return (rb&0xff00ff)|(g&0xff00);
}
void pixel(int x,int y,Color c) {
    if (x>=left && x<right && y>=top && y<bottom) surface[y*WIDTH+x]=c;
}
static inline void span(int l,int end,int y,Color c,int opacity) {
    if (l>=end) return;
    Color *d=surface+y*WIDTH+l;
    if (opacity==255) {
        size_t len=(end-l)/2;
        uint64_t pair=c|((uint64_t)c<<32);
        __asm__ volatile ("rep stosq":"+D"(d),"+c"(len):"a"(pair):"memory");
        if ((end-l)&1) *d=c;
    } else for (int i=l;i<end;i++,d++) *d=blend(*d,c,opacity);
}
static inline void row(int l,int end,int y,Color c,int opacity) {
    if (!cover || cover[y].right<=l || cover[y].left>=end)
        span(l,end,y,c,opacity);
    else {
        span(l,cover[y].left,y,c,opacity);
        span(cover[y].right,end,y,c,opacity);
    }
}
void box(int x,int y,int w,int h,Color c) {
    int l=max(left,x),end=min(right,x+w);
    if (l>=end) return;
    for (int j=max(top,y);j<min(bottom,y+h);j++)
        row(l,end,j,c,255);
}
void line(int x,int y,int X,int Y,Color c) {
    int dx=__builtin_abs(X-x),sx=x<X?1:-1;
    int dy=-__builtin_abs(Y-y),sy=y<Y?1:-1;
    int err=dx+dy;
    for (;;) {
        pixel(x,y,c);
        if (x==X && y==Y) break;
        int e=err*2;
        if (e>=dy) {err+=dy;x+=sx;}
        if (e<=dx) {err+=dx;y+=sy;}
    }
}
void circle(int x,int y,int r,Color c) {
    int w=r;
    for(int j=0;j<=r;j++) {
        while(w*w+j*j>r*r) w--;
        box(x-w,y+j,2*w+1,1,c);
        if(j) box(x-w,y-j,2*w+1,1,c);
    }
}
void shade(int x,int y,int w,int h,int radius,Color c,int opacity) {
    int r=min(radius,min(w/2,h/2));
    for (int j=max(top,y);j<min(bottom,y+h);j++) {
        int dy=r-min(j-y,y+h-1-j),inset=0;
        if (dy>0) while ((r-inset)*(r-inset)+dy*dy>r*r) inset++;
        int l=max(left,x+inset),end=min(right,x+w-inset);
        if (l<end) row(l,end,j,c,opacity);
    }
}
void roundbox(int x,int y,int w,int h,int r,Color c) {shade(x,y,w,h,r,c,255);}
void logo(int x,int y,Color c) {
    for (int i=0;i<16;i++) {
        box(x+9-i*3/5,y+i,5,1,c);
        box(x+16-i*3/5,y+i,5,1,c);
        box(x+16+i*3/5,y+i,5,1,c);
    }
}

typedef struct __attribute__((packed)) {uint32_t off;uint8_t advance,width;} Glyph;
int codepoint(const char **src) {
    const unsigned char *p=(const unsigned char *)*src;
    int first=*p++,v=first;
    if (first>=128) {
        unsigned n=first>=0xc2 && first<=0xdf?1:first>=0xe0 && first<=0xef?2:
                   first>=0xf0 && first<=0xf4?3:0;
        bool valid=n!=0;
        v=first&(63>>n);
        for (unsigned i=0;i<n;i++) {
            if ((p[i]&192)!=128) {valid=false;break;}
            v=(v<<6)|(p[i]&63);
        }
        if (!valid || (n==2 && v<0x800) || (n==3 && v<0x10000) ||
            (v>=0xd800 && v<0xe000) || v>0x10ffff) v='?';
        else p+=n;
    }
    *src=(const char *)p;
    return v;
}
static const uint32_t extra_glyphs[]={0xb7,0xab,0xbb,0x2014,0x2013,0x2026,0x2116,
    0xb0,0x2192,0x2190,0x2191,0x2193,0xd7,0xf7,0x2713};
static int glyph_id(int v) {
    if (v>=32 && v<127) return v-32;
    if (v>=0x410 && v<0x450) return 95+v-0x410;
    if (v==0x401 || v==0x451) return 159+(v==0x451);
    for (unsigned i=0;i<COUNT(extra_glyphs);i++) if (extra_glyphs[i]==(unsigned)v) return 161+i;
    return '?'-32;
}
/* Validate a single, NUL-terminated line against the actual bitmap atlas.
 * codepoint also maps malformed UTF-8 to '?'. Only a literal '?' counts. */
bool font_line(const char *s,unsigned limit) {
    while (*s) {
        const char *start=s;
        int c=codepoint(&s);
        if (!limit-- || (glyph_id(c)=='?'-32 && *start!='?')) return false;
    }
    return true;
}
static int draw_text(int x,int y,enum Face face,Color c,const char *s,bool draw) {
    const uint8_t *font=(const uint8_t *)font_data+font_data[face];
    const Glyph *map=(const Glyph *)(font+1);
    const uint8_t *bits=(const uint8_t *)(map+161+COUNT(extra_glyphs));
    int h=*font;
    while (*s) {
        const Glyph *g=map+glyph_id(codepoint(&s));
        if (draw && x<right && x+g->width>left) {
            for (int j=max(0,top-y);j<min(h,bottom-y);j++) {
                if (cover && x>=cover[y+j].left && x+g->width<=cover[y+j].right) continue;
                for (int i=max(0,left-x);i<min(g->width,right-x);i++) {
                    int idx=j*g->width+i;
                    int alpha=(bits[g->off+idx/2]>>((idx%2)*4))&15;
                    if (alpha) {
                        Color *dst=&surface[(j+y)*WIDTH+i+x];
                        *dst=blend(*dst,c,alpha*17);
                    }
                }
            }
        }
        x+=g->advance;
    }
    return x;
}
int text(int x,int y,enum Face f,Color c,const char *s) {return draw_text(x,y,f,c,s,true);}
int text_width(enum Face f,const char *s) {return draw_text(0,0,f,0,s,false);}
void center(int x,int y,enum Face f,Color c,const char *s) {text(x-text_width(f,s)/2,y,f,c,s);}
