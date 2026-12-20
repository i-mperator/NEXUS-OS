#include "desktop.h"

static void stroke(int x,int y,int a,int b,Color c) {
    line(x,y,a,b,c);line(x,y+1,a,b+1,c);line(x+1,y,a+1,b,c);
}
void icon(int id,int x,int y) {
    static const Color colors[]={0x283548,0x296cab,0xc97234,0x117a6e,0x453e78,0x525d73,0x874765,0x5461b6,0xb95e36,0x236b79};
    Color base=colors[id];
    roundbox(x,y,46,46,12,blend(base,INK,90));
    roundbox(x+1,y+1,44,44,11,base);
    for (int i=0;i<34;i++)
        shade(x+2,y+5+i,42,1,0,i<17?INK:BLACK,i<17?44-i*2:i-15);
    switch (id) {
    case TERM:
        roundbox(x+6,y+9,34,28,5,0x0c1421);
        stroke(x+12,y+16,x+18,y+22,AMBER);
        stroke(x+18,y+22,x+12,y+28,AMBER);
        box(x+22,y+27,10,2,INK);
        break;
    case FILES:
        roundbox(x+6,y+10,16,10,3,0xeaf6ff);
        roundbox(x+6,y+13,34,23,4,0xd3ecff);
        roundbox(x+6,y+17,34,19,4,0x7accff);
        box(x+11,y+17,24,1,0xb7e6ff);
        break;
    case NOTES:
        roundbox(x+10,y+6,26,34,4,0xffe6bc);
        box(x+10,y+12,26,2,0xd99f56);
        for (int i=0;i<3;i++) box(x+15,y+18+i*5,i==2?10:16,2,0xb38452);
        break;
    case MONITOR:
        roundbox(x+5,y+9,36,28,6,0x0b3036);
        for (int i=0;i<4;i++) box(x+10+i*7,y+14,1,18,0x145057);
        stroke(x+8,y+24,x+14,y+24,MINT);
        stroke(x+14,y+24,x+19,y+15,MINT);
        stroke(x+19,y+15,x+24,y+31,MINT);
        stroke(x+24,y+31,x+29,y+21,MINT);
        stroke(x+29,y+21,x+36,y+21,MINT);
        break;
    case ECHO:
        circle(x+23,y+23,12,0xffab6a);
        circle(x+25,y+21,10,0xffcf82);
        for (int i=0;i<2;i++) {
            for (int j=-19;j<=19;j++) {
                int k=0;
                while (j*j+14*k*k<361) k++;
                pixel(x+23+j,y+23-j/3+k+i,INK);
                if (j*j+(j/3+k)*(j/3+k)>144) pixel(x+23+j,y+23-j/3-k+i,INK);
            }
        }
        break;
    case STAGE:
        roundbox(x+6,y+9,34,27,6,0x112f40);
        for (int i=0;i<13;i++) box(x+18+i,y+15+i/2,1,16-(i/2)*2,MINT);
        break;
    case LIBRARY:
        roundbox(x+5,y+9,36,28,5,0x42232b);
        stroke(x+15,y+17,x+9,y+23,INK);
        stroke(x+9,y+23,x+15,y+29,INK);
        stroke(x+30,y+17,x+36,y+23,INK);
        stroke(x+36,y+23,x+30,y+29,INK);
        stroke(x+25,y+15,x+20,y+31,AMBER);
        break;
    case MUSIC:
        circle(x+13,y+32,5,INK);
        circle(x+29,y+28,5,INK);
        box(x+15,y+12,3,20,INK);
        box(x+31,y+8,3,20,INK);
        for (int i=0;i<5;i++) stroke(x+15,y+12+i,x+32,y+8+i,INK);
        break;
    case VAULT:
        circle(x+23,y+23,15,0xffd7df);
        circle(x+23,y+23,12,base);
        box(x+5,y+14,11,9,base);
        stroke(x+8,y+13,x+8,y+22,INK);
        stroke(x+8,y+22,x+16,y+20,INK);
        stroke(x+22,y+14,x+22,y+23,INK);
        stroke(x+22,y+23,x+29,y+27,INK);
        break;
    case SETTINGS:
        circle(x+23,y+23,14,0xd3dce8);
        box(x+20,y+6,6,35,0xd3dce8);box(x+6,y+20,35,6,0xd3dce8);
        for (int i=-2;i<3;i++) {
            line(x+12+i,y+12-i,x+34+i,y+34-i,0xd3dce8);
            line(x+12+i,y+34+i,x+34+i,y+12+i,0xd3dce8);
        }
        circle(x+23,y+23,8,base);
        circle(x+23,y+23,5,0x223041);
        break;
    }
}
