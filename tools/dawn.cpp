// Procedural desktop background. Emit BGRA scanlines directly into the OS image.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
using namespace std;

struct RGB {
    double r,g,b;
    RGB operator+(RGB v)const{return {r+v.r,g+v.g,b+v.b};}
    RGB operator*(double k)const{return {r*k,g*k,b*k};}
};
double sat(double x){return clamp(x,0.,1.);}
RGB mix(RGB a,RGB b,double t){t=sat(t);return a*(1-t)+b*t;}
double sq(double x){return x*x;}
double hash(int x,int y) {
    uint32_t v=uint32_t(x)*33298451u+uint32_t(y)*1487360291u;
    v=(v^(v>>16))*0x7feb352du;
    v=(v^(v>>15))*0x846ca68bu;
    return (v^(v>>16))/4294967296.;
}
double noise(double x,double y=0) {
    int a=floor(x),b=floor(y);
    double u=x-a,v=y-b;
    u=u*u*(3-2*u);v=v*v*(3-2*v);
    return ((1-u)*hash(a,b)+u*hash(a+1,b))*(1-v)+((1-u)*hash(a,b+1)+u*hash(a+1,b+1))*v;
}
double fbm(double x,double y=0,int n=5) {
    double amp=.5,r=0;
    for(int i=0;i<n;++i) {
        r+=noise(x,y)*amp;
        x=x*2.03+36;y=y*2.07+17;amp*=.53;
    }
    return r;
}
double haze[1024],slope[6][1024],ribbon[1024],bounds[1024];
double forest[1024];
void prepare() {
    for(int x=0;x<1024;x++) {
        haze[x]=fbm(x*.005,1);
        ribbon[x]=fbm(x*.009,3)+.2*fbm(x*.05,39)+hash(x,9)*.025;
        for(int i=0;i<6;i++) {
            double u=abs(x-530.)/520;
            slope[i][x]=545.+i*37-70*u*u-(80+15*i)*fbm(x*.006,i*7+6,8);
        }
        slope[4][x]+=115*exp(-sq((x-540)/250.));
        slope[5][x]+=160*exp(-sq((x-475)/270.));
        bounds[x]=760-135*sq((x-510.)/520)-100*fbm(x*.005,25,7);
        forest[x]=bounds[x];
    }
    for(int x=1;x<1023;x+=2) {
        double h=8+pow(hash(x,873),4)*75;
        for(int i=-int(h/8);i<=int(h/8);i++) if(x+i>=0 && x+i<1024) {
            double yy=bounds[x]-h+abs(i)*(6+hash(x+i,45)*5);
            forest[x+i]=min(forest[x+i],yy);
        }
    }
}
RGB giant(RGB sky,double x,double y) {
    double a=x-297,b=y-307;
    double u=.93233*a-.36161*b,v=.36161*a+.93233*b;
    double d=hypot(a,b),R=157;
    if (d>420) return sky;
    const RGB fire={255,165,89},ice={80,165,255};
    double l=sat((-a+b)/220+.45);
    double ring=hypot(u,v*4.85);
    double fog=exp(-abs(d-R)/30);
    sky=sky+mix(ice,fire,l)*(fog*.33);
    if(d<R) {
        double z=sqrt(R*R-d*d);
        double lat=v+z*.202;
        double swirl=fbm(u*.023,lat*.11,5);
        double bands=fbm((lat+swirl*6)*.07,42,6);
        double stripe=fbm(lat*.35+swirl*.9,22);
        double light=sat((-a*.77+b*.68-z*.18)/R);
        double albedo=sat(bands*1.65+stripe*.3-.25);
        RGB tint=mix({173,67,61},{255,213,145},albedo);
        double shade=(v>0 && v<40 && u<0)? .52+.25*stripe:1.;
        RGB lit=tint*((.36+.84*light)*shade)+RGB{40,24,46};
        RGB night=mix({12,16,39},{55,69,105},bands*.31+stripe*.14);
        RGB body=mix(night,lit,light*2.7);
        double rim=pow(d/R,8);
        body=body+mix(ice,fire,l)*(rim*(.20+light*.64)+.5*pow(d/R,80));
        sky=mix(sky,body,R-d);
    } else sky=sky+mix(ice,fire,l)*(exp(-(d-R)/3)*.65);
    if ((v>0 || d>=R) && ring>184 && ring<341) {
        double a=fbm(ring*.12,5)+noise(ring*.8)*.21;
        double opacity=(ring<206?.26:ring>313?.31:ring>292?.68:1);
        if ((ring>274 && ring<284) || (ring>311 && ring<314)) opacity*=.12;
        if (u>100 && v<0 && v>-32) opacity*=.33;
        RGB color=mix({119,143,212},{255,213,167},sat(1.35-ring*.002+v*.003));
        sky=mix(sky,color*(.46+a*.88),opacity*(a+.11)*sat((ring-184)/20)*sat((341-ring)/26));
    }
    return sky;
}
RGB scene(int x,int y,int theme) {
    double grain=hash(x,y)-.5;
    double yf=y/562.;
    RGB start=theme?RGB{3,10,19}:RGB{8,12,35};
    RGB horizon=theme?RGB{46,124,145}:RGB{238,124,96};
    RGB medium=theme?RGB{8,47,63}:RGB{45,57,112};
    RGB sky=mix(start,medium,pow(yf,1.15));
    sky=mix(sky,horizon,pow(yf,4.3));
    double cloud=fbm(x*.003,y*.008,6);
    sky=sky+RGB{94,83,142}*((cloud-.39)*.42);
    double dust=exp(-sq((x*.28+y-365+cloud*166)/123.));
    sky=sky+RGB{74,126,180}*(dust*max(0.,cloud-.38));
    if (theme) {
        double h=y-245-ribbon[x]*90-50*sin(x*.009);
        sky=sky+mix({87,105,253},{32,253,176},sat(x*.002+sin(x*.01)*.45))*
          ((.52+.6*ribbon[x])*exp(-abs(h)/(h<0?88.:16.))*sat(.35+ribbon[x]*.45));
    }
    if(y<485) {
        double star=hash(y+2003,x+2);
        if(star>.993) sky=sky+RGB{217,232,255}*(pow((star-.993)/.007,5)*.8*sat(1.4-yf));
        if(!theme) sky=giant(sky,x,y);
    }
    for(int i=0;i<6;i++) if (y>=slope[i][x]) {
        double depth=y-slope[i][x];
        RGB peak=mix(theme?RGB{28,85,104}:RGB{80,64,96},{11,19,39},i*.21);
        RGB atmosphere=theme?RGB{59,140,146}:RGB{232,131,117};
        double illum=sat((slope[i][x]-slope[i][min(1023,x+6)])*.11+.2);
        double detail=fbm((x+y*.52)*.08,y*.02,4);
        sky=peak+atmosphere*(exp(-depth/18.)*illum*detail*(.55-i*.09));
        sky=mix(sky,atmosphere,sat(depth/98.)*(.46-i*.073));
    }
    if (y>573 && y<bounds[x] && y<slope[4][x] && y<slope[5][x]) {
        double light=fbm(x*.03,y*.88,4);
        sky=mix({21,36,60},{74,93,123},light);
        sky=sky+RGB{244,138,84}*(.85*light*exp(-sq((x-435.)/107.))*(theme?.05:1));
    }
    if (y>=forest[x]) sky=mix({11,19,33},{4,8,17},(y-555.)/200);
    if (y>bounds[x]) sky=sky*(.74+.23*cloud);
    return sky+RGB{1,1,1}*(grain*5);
}
int main() {
    prepare();
    for (int k=0;k<2;k++) for(int y=0;y<768;y++) for(int x=0;x<1024;x++) {
        RGB c=scene(x,y,k);
        for(double v:{c.b,c.g,c.r}) putchar((unsigned char)clamp(v,0.,255.));
        putchar(0);
    }
    return ferror(stdout)?1:0;
}
