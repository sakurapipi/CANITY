#include "network/net_visible_specials.h"
#include "ai_steering.h"
#include "item_effects.h"
#include "vertical258.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
static void U16(uint8_t*b,unsigned x){b[0]=(uint8_t)x;b[1]=(uint8_t)(x>>8);}
static unsigned Get16(const uint8_t*b){return b[0]|(unsigned)b[1]<<8;}
size_t NetWriteVisibleSpecials(uint8_t*b,size_t cap,const CoopWorldState*w,int pid){
    if(!b||!w||cap<3||(unsigned)pid>=4)return 0;
    const CoopPlayerState*p=&w->players[pid];
    unsigned mask=0;size_t n=3;b[0]=0xB7;b[1]=1;b[2]=0;
    if(!p->active||p->region!=COOP_REGION_MAZE||p->hiddenIn>=0||p->seat!=COOP_SEAT_CONNECTED||p->life==COOP_LIFE_DEAD)return 3;
    for(int i=0;i<3;i++){const CoopSpecialActor*a=&w->special.actor[i];
        if(!a->active||!isfinite(a->x)||!isfinite(a->y)||a->x<0||a->y<0||a->x>=MAP_WIDTH||a->y>=MAP_HEIGHT||
           hypotf(p->posX-a->x,p->posY-a->y)>12||!AiVisualLOS(p->posX,p->posY,a->x,a->y)
           ||!VerticalContact(p->posX,p->posY,a->x,a->y)||SegmentInSmoke(p->posX,p->posY,a->x,a->y))continue;
        if(n+8>cap||a->phase<0||a->phase>4||!isfinite(a->heading)||!isfinite(a->timer))return 0;
        U16(b+n,(unsigned)(a->x*256));U16(b+n+2,(unsigned)(a->y*256));b[n+4]=(uint8_t)a->phase;
        float ang=fmodf(a->heading,6.2831853f);if(ang<0)ang+=6.2831853f;b[n+5]=(uint8_t)(ang*40.743665f);
        U16(b+n+6,(unsigned)(fminf(60,fmaxf(0,a->timer))*100+.5f));n+=8;mask|=1u<<i;
    }
    b[2]=(uint8_t)mask;return n;
}
int NetReadVisibleSpecials(const uint8_t*b,size_t len,CoopWorldState*w){
    if(!b||!w||len<3||b[0]!=0xB7||b[1]!=1||(b[2]&~7u))return 0;
    size_t n=3;CoopSpecialActor draft[3]={{0}};
    for(int i=0;i<3;i++){draft[i].target=draft[i].spot=-1;if(!(b[2]&(1u<<i)))continue;
        if(n+8>len||b[n+4]>4||Get16(b+n)>=MAP_WIDTH*256u||Get16(b+n+2)>=MAP_HEIGHT*256u||Get16(b+n+6)>6000)return 0;
        draft[i].active=1;draft[i].x=Get16(b+n)/256.f;draft[i].y=Get16(b+n+2)/256.f;draft[i].phase=b[n+4];
        draft[i].heading=b[n+5]*(6.2831853f/256);draft[i].timer=Get16(b+n+6)*.01f;n+=8;
    }
    if(n!=len)return 0;
    memcpy(w->special.actor,draft,sizeof draft);return 1;
}
