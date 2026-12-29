#ifndef CANITY_WRIST_TARGET_H
#define CANITY_WRIST_TARGET_H
#include "common.h"
/* Two independent histories keep old in-progress saves on the 2.55 rotation. */
static inline int WristSelectResponsive(const Container *boxes,int count,int level,float x,float y,
                              int live,unsigned vault,int invested,float now,unsigned seed,float releaseDelay){
    static float releaseAt,lastTime;
    static unsigned previousLocks,opened,layout;
    static int target=-1;
    unsigned signature=2166136261u^(unsigned)level^seed^(live?0x80000000u:0),locked=0,available=0;
    for(int i=0;i<count&&i<MAX_CONTAINERS;i++){
        const Container *c=&boxes[i];
        signature=(signature^(unsigned)(int)(c->x*128))*16777619u;
        signature=(signature^(unsigned)(int)(c->y*128))*16777619u;
        if(!c->active||c->searched||c->mimicHost)continue;
        available|=1u<<i;
        if(c->locked)locked|=1u<<i;
    }
    if(signature!=layout || now<lastTime){releaseAt=0;layout=signature;previousLocks=opened=0;target=-1;}
    lastTime=now;
    unsigned unlocked=previousLocks&~locked&available;
    if(live && target>=0 && (unlocked&(1u<<target)))releaseAt=now+fmaxf(.08f,fminf(.6f,releaseDelay));
    opened=(opened|previousLocks)&~locked;
    previousLocks=locked;
    /* Keep lock history independent of range. Walking away must never
       consume a chest. Filter before prioritising or retaining a target. */
    unsigned nearby=0;
    for(int i=0;i<count&&i<MAX_CONTAINERS;i++)if(available&(1u<<i)){
        if(abs((int)floorf(boxes[i].x)-(int)x)<=4 && abs((int)floorf(boxes[i].y)-(int)y)<=4)
            nearby|=1u<<i;
    }
    unsigned pending=locked&nearby;
    if(!pending)pending=nearby&~opened;
    if(live){
        if(target>=0 && now<releaseAt && (nearby&(1u<<target)))return target;
        releaseAt=0;
        unsigned ordinary=nearby&~vault;
        pending=ordinary&locked;
        if(!pending)pending=ordinary&~opened;
        if(!pending && invested)pending=vault&nearby&~opened;
        if(!pending)pending=nearby&~opened;
        if(!pending)pending=ordinary?ordinary:nearby;
    }
    if(target>=0 && (pending&(1u<<target)))return target;
    target=-1;
    float best=1.e20f;
    for(int i=0;i<count&&i<MAX_CONTAINERS;i++)if(pending&(1u<<i)){
        float dx=boxes[i].x-x,dy=boxes[i].y-y,d=dx*dx+dy*dy;
        if(d<best){target=i;best=d;}
    }
    return target;
}
static inline int WristSelect(const Container *boxes,int count,int level,float x,float y,
                              int live,unsigned vault,int invested,float now,unsigned seed){
    return WristSelectResponsive(boxes,count,level,x,y,live,vault,invested,now,seed,.6f);
}
typedef struct { float angle,lastTime; unsigned key; int valid; } WristNeedleState;
static inline float WristNeedleResponse(WristNeedleState *s,float goal,float now,unsigned key,float speed,int valid) {
    if(!valid){s->valid=0;return 0.f;}
    if(!s->valid || key!=s->key || now<s->lastTime){
        s->angle=goal;s->valid=1;s->key=key;
    }else{
        float dt=fminf(.25f,fmaxf(0,now-s->lastTime));
        /* Same calibrated eventual direction for all ranks. Change only the
           settling rate, without overshoot or a wider indicated angle. */
        s->angle+=(goal-s->angle)*(1.f-expf(-12.f*fmaxf(1.f,speed)*dt));
    }
    s->lastTime=now;
    return s->angle;
}
static inline int WristChestTarget(const Container *boxes,int count,int level,float x,float y){
    return WristSelect(boxes,count,level,x,y,0,0,0,0,0);
}
#endif
