#ifndef CANITY_WRIST_TARGET_H
#define CANITY_WRIST_TARGET_H
#include "common.h"
static inline int WristChestTarget(const Container *boxes,int count,int level,float x,float y){
    static unsigned previousLocks,opened,layout;
    static int target=-1;
    unsigned signature=2166136261u^(unsigned)level,locked=0,available=0;
    for(int i=0;i<count&&i<MAX_CONTAINERS;i++){
        const Container *c=&boxes[i];
        signature=(signature^(unsigned)(c->x*128))*16777619u;
        signature=(signature^(unsigned)(c->y*128))*16777619u;
        if(!c->active||c->searched||c->mimicHost)continue;
        available|=1u<<i;
        if(c->locked)locked|=1u<<i;
    }
    if(signature!=layout){layout=signature;previousLocks=opened=0;target=-1;}
    opened=(opened|previousLocks)&~locked;
    previousLocks=locked;
    /* Keep lock history independent of range. Walking away must never
       consume a chest. Filter before prioritising or retaining a target. */
    unsigned nearby=0;
    for(int i=0;i<count&&i<MAX_CONTAINERS;i++)if(available&(1u<<i)){
        if(abs((int)boxes[i].x-(int)x)<=4 && abs((int)boxes[i].y-(int)y)<=4)
            nearby|=1u<<i;
    }
    unsigned pending=locked&nearby;
    if(!pending)pending=nearby&~opened;
    if(target>=0 && (pending&(1u<<target)))return target;
    target=-1;
    float best=1.e20f;
    for(int i=0;i<count&&i<MAX_CONTAINERS;i++)if(pending&(1u<<i)){
        float dx=boxes[i].x-x,dy=boxes[i].y-y,d=dx*dx+dy*dy;
        if(d<best){target=i;best=d;}
    }
    return target;
}
#endif
