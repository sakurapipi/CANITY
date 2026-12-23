#ifndef CANITY_FIELD_HARDWARE_H
#define CANITY_FIELD_HARDWARE_H
#include "ui_field_style.h"
/* Stamped sheet, retaining edges and inset screws. All marks sit inside the
   existing surface; no additional HUD panels or clickable rectangles. */
static inline void FieldScrew(int x,int y,int r) {
    if(r<2)return;
    BlendRectWin(x-r+1,y-r,x+r-1,y+r,0x101319,.95f);
    BlendRectWin(x-r,y-r+1,x+r,y+r-1,0x827a66,.92f);
    BlendRectWin(x-r+1,y-1,x+r-1,y+1,0x2a2824,1);
    BlendRectWin(x-r+1,y-r+1,x+r-1,y-r+2,0xc6b89b,.8f);
}
static inline void FieldLip(int x,int y,int r,int b,int thickness,int inset) {
    if(r-x<6 || b-y<6)return;
    int t=thickness>0?thickness:1;
    if(t>1+UIS(24)/14)t=1+UIS(24)/14;
    if(t>(r-x)/4)t=(r-x)/4;
    if(t>(b-y)/4)t=(b-y)/4;
    const unsigned hi=inset?0x101217:0xc9b797,lo=inset?0x998e76:0x0b0d10;
    BlendRectWin(x,y,r,y+t,hi,.77f);BlendRectWin(x,y+t,x+t,b,hi,.63f);
    BlendRectWin(x+t,b-t,r,b,lo,.83f);BlendRectWin(r-t,y+t,r,b-t,lo,.82f);
}
static inline void FieldChassis(int x,int y,int r,int b,int type) {
    const int w=r-x,h=b-y,rivet=2+UIS(24)/12;
    if(w<UIS(100) || h<UIS(90))return;
    static const unsigned alloys[]={0x6d5849,0x535955,0x48575c,0x454d54,0x685a48,0x715547,0x4b4d59};
    type=(int)((unsigned)type%7u);
    const unsigned metal=alloys[type];
    const int rim=UIS(10),th=1+UIS(24)/14;
    /* Scuffs stay on the chassis; no random flicker or full-panel noise pass. */
    BlendRectWin(x+th,y+th,x+rim,b-th,metal,.81f);
    BlendRectWin(r-rim,y+th,r-th,b-th,metal,.81f);
    for(int j=0;j<2;j++){
        int a=j?r-rim:x+th,z=j?r-th:x+rim;
        BlendRectWin(a,y+rim,a+1,b-rim,0xeed9ac,.44f);
        BlendRectWin(z-1,y+rim,z,b-rim,0x0d0908,.73f);
        for(int i=0;i<5;i++){
            int yy=y+h/2+(i-2)*(th+3);
            BlendRectWin(a+1,yy,z-1,yy+th,0x120f0e,.94f);
            BlendRectWin(a+1,yy+th,z-1,yy+th+1,0xd7b996,.56f);
        }
    }
    FieldLip(x+1,y+1,r-1,b-1,th,0);
    for(int i=0;i<8;i++){
        int yy=y+rim+(h-2*rim)*((i*37+type*11)%97)/97;
        int n=2+(i+type)%3;
        BlendRectWin(x+th,yy,x+th+n,yy+1,0xe2c4a2,.57f);
        BlendRectWin(r-rim,yy+1,r-rim+n+1,yy+2,0x190f0b,.7f);
    }
    for(int i=0;i<4;i++)FieldScrew((i&1)?r-rim:x+rim,(i&2)?b-rim:y+rim,rivet);
}
#endif
