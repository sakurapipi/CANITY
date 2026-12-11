#include "common.h"
#include "room_material.h"

/* All relief is inked into the existing atlas at theme-build time. The raycaster
 * writes 2x2 blocks at 128x128: author on that actual 64x64 logical grid so
 * highlights survive sampling and a panel is not repeated four times per wall.
 * Only neutral/value contrast here: signal colours belong to gameplay. */
static int signedGrain(int x,int y,int salt) {
    unsigned n=(unsigned)x*1597334677u ^ (unsigned)y*3812015801u ^ (unsigned)salt*2246822519u;
    n ^= n>>15;
    return (int)(n%5u)-2;
}

/* Raised top/left and shaded bottom/right, followed by a quiet channel. */
static int joint(int v,int span) {
    if(v==0)return -16;
    if(v==1)return 9;
    if(v==span-1)return -7;
    return 0;
}
static int pin(int x,int y) {
    if(x==0 && y==0)return 15;
    if(x==1 && y==0)return 6;
    if((x==0 || x==1) && y==1)return -13;
    return 0;
}
static int wave(int i) {
    /* Continuous across the texture boundary; range -8..8. */
    int t=i&31;
    return t<=16?t-8:24-t;
}
static int wallRelief(int theme,int x,int y) {
    int u=x&31,v=y&31;
    switch(theme){
    case 0:{ /* Split-face masonry: staggered beds, differently cut blocks. */
        int row=y>>4,stagger=(x+((row&1)<<4))&63;
        int sx=stagger&31,sy=y&15,tone=signedGrain(stagger>>5,row,1)*2;
        return joint(sx,32)+joint(sy,16)+tone+
               ((sy==2 && sx>5 && sx<23)?5:0)+
               ((sy==12+(sx>>4) && sx>8 && sx<23)?-5:0);
    }
    case 1:{ /* Rolled steel plates, paired fasteners, recessed vent louvres. */
        int d=joint(u,32)+joint(v,32)+(x>>5?2:-2);
        int bx=(u>15?u-27:u-4),by=(v>15?v-27:v-4);
        d+=pin(bx,by);
        if(u>=7 && u<=24 && v>=12 && v<=21)
            d+=((v-12)%4==0?-14:(v-12)%4==1?8:0);
        return d;
    }
    case 2:{ /* Waxed dark timber, framed panelling above a continuous dado. */
        if(y>=42 && y<=47)return y==42?-17:y==43?12:y==46?6:y==47?-12:3;
        if(u<4 || u>=28)return joint(u,32)+4;
        if(v>=5 && v<=26 && u>=5 && u<=26) {
            if(u==5 || v==5)return -13;
            if(u==26 || v==26)return 8;
            return -3+wave(2*u+(y>>3))/3;
        }
        return 2;
    }
    case 3:{ /* Glazed ceramic tiles; bevel and gently changing glaze, not dirt. */
        int sx=x&15,sy=y&15;
        int d=joint(sx,16)+joint(sy,16)+signedGrain(x>>4,y>>4,7)*2;
        if(sy==3 && sx>=3 && sx<=10)d+=5;
        if(y>=36 && y<40)d+=y==36?-8:y==39?7:-2;
        return d;
    }
    case 4:{ /* Frosted channels. A broad ridged profile reads from across a room. */
        int sx=x&15,d=joint(sx,16)+wave(2*sx)/2;
        if(sx>2 && sx<14 && (v==8 || v==9))d+=v==8?-13:8;
        if(sx>3 && sx<13 && v>17 && v<25 && sx+v==29)d+=9;
        return d;
    }
    case 5:{ /* Cast iron with a collared conduit, riveted flanges and seams. */
        int d=joint(u,32)+joint(v,32)+wave(y+wave(x+9)/2)/3;
        /* Interrupted die scratches on the open face; restrained enough not
           to read as writing or a new interaction target. */
        if(x>=17 && x<=26 && y>=42 && y<=51) {
            int nick=y-42-(x-17)/3;
            if(nick==1 || (nick==4 && x<23)) d-=8;
            if(nick==2 && x<25)d+=4;
        }
        if(x>=8 && x<=15) {
            static const signed char conduit[8]={-12,3,11,13,7,0,-9,-13};
            d+=conduit[x-8];
            if(v==8 || v==11)d+=v==8?9:-10;
        } else if(x>=34 && x<=57 && y>=13 && y<=34) {
            /* A shallow, vented casting (no glow, labels, handles or opening). */
            int a=x-34,b=y-13;
            if(a==0 || b==0)d+=11;
            else if(a==23 || b==21)d-=16;
            else {
                d-=3;
                d+=pin(a<12?a-2:a-20,b<10?b-2:b-18);
                if(a>=5 && a<=18 && b>=6 && b<=15) {
                    int slot=(b-6)&3;
                    d+=slot==0?-21:slot==1?-12:slot==2?11:1;
                }
            }
        } else if(u>=3 && u<=5) d+=pin(u-3,(v&15)-4);
        return d;
    }
    default:{ /* Organic strata: broad shadowed ribs and a few fine tributaries. */
        int sy=(y+wave(x)/2+wave(x+9)/3)&15;
        int d=sy==0?-15:sy==1?-8:sy==2?11:sy==3?7:0;
        if(sy>6 && sy<11 && ((x-sy)&31)==9)d-=7;
        return d;
    }
    }
}

static int horizontalRelief(int theme,int x,int y,int floor) {
    int u=x&31,v=y&31;
    if(!floor) {
        if(theme==6) return wallRelief(theme,x,y)/2;
        /* Ceilings are deliberately quieter than walls and routes. */
        int joist=joint(v,32);
        return joist/2 + (v>3 && v<8?3:0) + joint(u,32)/3 +
               (theme==1 || theme==5?pin(u-4,v-3)/2:0);
    }
    switch(theme) {
    case 0:return joint((x+((y>>5)*16))&31,32)+joint(v,32)+signedGrain(x>>4,y>>4,12)*2;
    case 1:return joint(u,32)+joint(v,32)+pin(u-4,v-4)+((u>=13 && u<=18)?(u==13?-8:3):0);
    case 2:return joint(u,32)+joint(y&15,16)+wave(x+(y>>3))/3;
    case 3:return joint(x&15,16)+joint(y&15,16)+signedGrain(x>>4,y>>4,3)*2;
    case 4:return joint((x+y)&31,32)+wave(y)/3;
    case 5:{
        /* Stamped non-slip tread, alternating its diagonal on each row. */
        int local=y&7,rx=(x+((y>>3)&1)*4)&7;
        int tread=local>=2 && local<=4 && rx==(((y>>3)&1)?7-local:local);
        return joint(u,32)+joint(v,32)+(tread?7:0);
    }
    default:return wallRelief(6,y,x)/2 + wave(y)/3;
    }
}
static int channel(int n){return n<0?0:n>255?255:n;}

unsigned RoomMaterialSample(int theme,int x,int y,int surface){
    static const unsigned char palette[7][3][3]={
        {{87,82,74},{66,61,53},{31,34,34}},{{65,81,87},{40,54,58},{21,32,36}},
        {{99,38,27},{54,24,22},{32,17,19}},{{117,131,114},{60,79,67},{35,47,42}},
        {{60,111,139},{28,63,84},{21,41,57}},{{115,83,46},{65,48,28},{38,31,25}},
        {{106,50,37},{62,33,25},{38,23,22}}
    };
    if((unsigned)theme>=7)theme=0;
    if((unsigned)surface>=3)surface=0;
    x=((unsigned)x&127u)>>1;y=((unsigned)y&127u)>>1;
    int relief=(surface==0?wallRelief(theme,x,y):horizontalRelief(theme,x,y,surface==1));
    int d=relief+signedGrain(x>>1,y>>1,theme+surface);
    const unsigned char* p=palette[theme][surface];
    return (unsigned)(channel(p[0]+d)<<16|channel(p[1]+d)<<8|channel(p[2]+d));
}

unsigned StoryMaterialSample(int chapter,int x,int y,int surface) {
    static const unsigned palette[3][3]={
        {0x76634d,0x524433,0x302a24},
        {0x594474,0x3a2b54,0x2c213e},
        {0x78602f,0x54472b,0x383023}
    };
    if ((unsigned)(chapter-1)>=3 || (unsigned)surface>=3) return 0;
    unsigned color=palette[chapter-1][surface];
    /* Keep legacy signage coordinates/colours exact. Only neutral backing
       panels get relief, in the full native atlas rather than repeated signs. */
    int ax=((unsigned)x&127u)>>1,ay=((unsigned)y&127u)>>1;
    x&=63;y&=63;
    int joint,detail;
    if (chapter==1) {
        joint=surface==0?x%32<2:(x%32<2 || y%32<2);
        detail=surface==1?(y==24 || y==26) && x%16<10:x%32==4 && y%32==4;
        if (detail) return 0xa77c4e;
    } else if (chapter==2) {
        joint=surface==0?x%32<2:(x%32<2 || y%32<2);
        if (surface==0 && x>=8 && x<=56) {
            if ((y>=16 && y<=18) || (y>=36 && y<=38 && x<42)) return 0x916bcb;
            if (y>=24 && y<=31 && x%12<6) return 0x684f92;
        }
        if (surface==1 && ((x==10 && y%32<25) || (y==22 && x%16<10))) return 0x805eb9;
        detail=x%32==4 && y%32==4;
    } else {
        joint=x%32<2 || y%32<2;
        int hazard=surface==0?(y>=39 && y<49):surface==1?(x>=4 && x<12):0;
        if (hazard) return (x+y)%16<8?0xcaa034:0x292622;
        if (surface==0 && y>=7 && y<11 && x>=8 && x<=56) return 0x9e7426;
        detail=x%32==4 && y%32==4;
    }
    int backing=chapter==1?2:chapter==2?1:5;
    int relief=surface==0?wallRelief(backing,ax,ay):horizontalRelief(backing,ax,ay,surface==1);
    int delta=joint?-17:detail?12:relief/2+signedGrain(ax>>1,ay>>1,chapter);
    int r=(int)((color>>16)&255)+delta,g=(int)((color>>8)&255)+delta,b=(int)(color&255)+delta;
    return (unsigned)(r<<16|g<<8|b);
}
