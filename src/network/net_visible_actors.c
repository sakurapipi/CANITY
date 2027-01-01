#include "network/net_visible_actors.h"
#include "common.h"
#include "entity.h"
#include "state.h"
#include "coop/coop_sim.h"
#include "station_combat_p6.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

/* Up to two light-seekers plus the Collector; positions are 1/256 of a tile.
 * We only sample visibility in the observer's actual world. The base single-player
 * actor updater is never run on the remote client. No loot/AI internals are sent. */
typedef char RequireTwoLightSeekers[LIGHTBEAST_MAX == 2 ? 1 : -1];
static void W32(uint8_t *b,uint32_t x){for(int i=0;i<4;i++) b[i]=(uint8_t)(x>>(i*8));}
static uint32_t R32(const uint8_t *b){return (uint32_t)b[0]|((uint32_t)b[1]<<8)|((uint32_t)b[2]<<16)|((uint32_t)b[3]<<24);}
static void WPos(uint8_t *b,float x){ unsigned v=(unsigned)(x*256.0f); b[0]=(uint8_t)v;b[1]=(uint8_t)(v>>8);}
static float RPos(const uint8_t *b){return ((unsigned)b[0]+((unsigned)b[1]<<8))/256.0f;}

size_t NetWriteVisibleActors(uint8_t *bytes,size_t cap,const CoopWorldState *w,int pid){
    if(!bytes||cap<NET_AUX_MAX_BYTES||!w||pid<0||pid>=COOP_MAX_PLAYERS)return 0;
    W32(bytes,w->matchId);W32(bytes+4,w->tickCount);W32(bytes+8,(uint32_t)w->floor);
    bytes[12]=0;
    const CoopPlayerState *obs=&w->players[pid];
    size_t n=13;
    if(obs->active && obs->region==COOP_REGION_MAZE)for(int i=0;i<NET_AUX_ACTOR_COUNT;i++){
        int light=i<LIGHTBEAST_MAX;
        int active=light?lightBeasts[i].active:CollectorActive();
        if(!active)continue;
        float x=light?lightBeasts[i].x:CollectorX(),y=light?lightBeasts[i].y:CollectorY();
        if(!(x>=0&&y>=0&&x<MAP_WIDTH&&y<MAP_HEIGHT)||!HasLOS(obs->posX,obs->posY,x,y))continue;
        bytes[12]|=(uint8_t)(1u<<i);WPos(bytes+n,x);WPos(bytes+n+2,y);n+=4;
    }
    /* Sensed marks are coarse HUD information. Never send coordinates beyond LOS. */
    bytes[n++]=0xa7;
    for(int i=0;i<MON_HUNTER_MAX;i++)bytes[n++]=(uint8_t)lroundf(fminf(3,fmaxf(0,w->threatMarkedT[i]))*80.f);
    /* Slot slots 0..8 define art; filter actual field position from this observer.
       A complete visible set makes loss harmless; a missing field is expired/occluded. */
    bytes[n++]=0xb1;size_t maskPos=n;bytes[n++]=0;bytes[n++]=0;
    for(int i=0;i<COOP_FIELD_SLOTS;i++){
        const CoopField *f=&w->fields[i];
        if(!obs->active || !(f->ttl>0&&f->ttl<=4095.f) || (unsigned)f->owner>=COOP_MAX_PLAYERS ||
           f->region!=obs->region || !(f->x>=0&&f->y>=0&&f->x<MAP_WIDTH&&f->y<MAP_HEIGHT))continue;
        float x=f->region==COOP_REGION_MAZE?obs->posX:obs->airX;
        float y=f->region==COOP_REGION_MAZE?obs->posY:obs->airY;
        if(hypotf(x-f->x,y-f->y)>24.f)continue;
        if(f->region==COOP_REGION_MAZE){if(!HasLOS(x,y,f->x,f->y))continue;}
        else if(f->region!=COOP_REGION_AIRLOCK_EAST || obs->cabinBoothSlot>=0 || !AirP6LocalClear(x,y,f->x,f->y))continue;
        bytes[maskPos+(i>>3)]|=(uint8_t)(1u<<(i&7));
        bytes[n++]=(uint8_t)(f->owner | ((unsigned)f->region<<2));
        WPos(bytes+n,f->x);WPos(bytes+n+2,f->y);n+=4;
        unsigned ttl=(unsigned)ceilf(f->ttl*16);bytes[n++]=(uint8_t)ttl;bytes[n++]=(uint8_t)(ttl>>8);
    }
    bytes[n++]=0xb2;bytes[n++]=(uint8_t)(w->finalControl>=0 && w->finalControl<=3?w->finalControl:0);
    size_t personal=NetWriteVisibleSpecials(bytes+n,cap-n,w,pid);
    return personal?n+personal:0;
}
int NetReadVisibleActors(const uint8_t *b,size_t len,CoopWorldState *w,uint32_t *lastTick){
    if(!b||!w||!lastTick||len<13||len>NET_AUX_MAX_BYTES)return 0;
    uint32_t tick=R32(b+4);
    if(R32(b)!=w->matchId||R32(b+8)!=(uint32_t)w->floor||
       (*lastTick&&(int32_t)(tick-*lastTick)<=0)||(b[12]&~7u))return 0;
    size_t n=13;float x[NET_AUX_ACTOR_COUNT]={0},y[NET_AUX_ACTOR_COUNT]={0};
    for(int i=0;i<NET_AUX_ACTOR_COUNT;i++)if(b[12]&(1u<<i)){
        if(n+4>len)return 0;
        x[i]=RPos(b+n);y[i]=RPos(b+n+2);n+=4;
        if(x[i]>=MAP_WIDTH||y[i]>=MAP_HEIGHT)return 0;
    }
    float marks[MON_HUNTER_MAX]={0};
    if(n<len){
        if(n+1+MON_HUNTER_MAX>len || b[n++]!=0xa7)return 0;
        for(int i=0;i<MON_HUNTER_MAX;i++){if(b[n]>240)return 0;marks[i]=b[n++]/80.f;}
    }
    CoopField fields[COOP_FIELD_SLOTS]={0};
    if(n<len){
        if(len-n<3 || b[n++]!=0xb1)return 0;
        unsigned mask=(unsigned)b[n]|((unsigned)b[n+1]<<8);n+=2;
        if(mask>>COOP_FIELD_SLOTS)return 0;
        for(int i=0;i<COOP_FIELD_SLOTS;i++)if(mask&(1u<<i)){
            if(len-n<7)return 0;
            CoopField*f=&fields[i];unsigned tag=b[n++];f->owner=tag&3u;f->region=(CoopRegion)(tag>>2);
            if(f->region!=COOP_REGION_MAZE && f->region!=COOP_REGION_AIRLOCK_EAST)return 0;
            f->x=RPos(b+n);f->y=RPos(b+n+2);n+=4;
            f->ttl=((unsigned)b[n]+((unsigned)b[n+1]<<8))/16.f;n+=2;
            if(!(f->ttl>0)||f->x>=MAP_WIDTH||f->y>=MAP_HEIGHT)return 0;
        }
    }
    int control=0;
    if(n<len){if(len-n<2||b[n++]!=0xb2||b[n]>3)return 0;control=b[n++];}
    if(n<len && !NetReadVisibleSpecials(b+n,len-n,w))return 0;
    w->finalControl=control;
    memcpy(w->fields,fields,sizeof fields);CoopFieldsProjectNative();
    for(int i=0;i<MON_HUNTER_MAX;i++)w->threatMarkedT[i]=marks[i];
    for(int i=0;i<LIGHTBEAST_MAX;i++){
        lightBeasts[i].active=(b[12]&(1u<<i))!=0;
        lightBeasts[i].x=x[i];lightBeasts[i].y=y[i];
    }
    CollectorSetRemotePose((b[12]&4u)!=0,x[2],y[2]);*lastTick=tick;return 1;
}
