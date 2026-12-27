/* Physical shapes for live movable scenery. The map/path views read exactly the
   same discs as player collision. A floor has one shelf, one shutter and at
   most one running F8 seal; future duplicate art is still safe. */
#ifndef CANITY_ROOM_BARRIER_VIEW_H
#define CANITY_ROOM_BARRIER_VIEW_H
#include "environment_256.h"
typedef struct {float x,y,r2;} RoomBarrierDisc;
static inline int RoomBarrierFromObject(const EnvWorldObject *o,RoomBarrierDisc *b){
    if(!o||!o->active)return 0;
    float r2=o->kind==ENV_OBJ_MOVABLE_SHELF?.36f:
      (o->kind==ENV_OBJ_ROLL_SHUTTER&&o->state&&o->timer>0?.49f:0);
    if(r2==0)return 0;
    *b=(RoomBarrierDisc){o->x,o->y,r2};return 1;
}
static inline int RoomBarriersForNavigation(RoomBarrierDisc *out){
    if(!CanityRules256Active())return 0;
    float x,y;int n=0;
    if(Env256SealPosition(&x,&y))out[n++]=(RoomBarrierDisc){x,y,.64f};
    int count=Env256WorldObjectCount();
    for(int i=0;i<count;++i)if(RoomBarrierFromObject(Env256WorldObjectAt(i),out+n))++n;
    return n;
}
static inline int RoomBarriersCutLane(const RoomBarrierDisc *b,int count,float x,float y,float a,float c){
    float dx=a-x,dy=c-y,dd=dx*dx+dy*dy;
    for(int i=0;i<count;i++){
        float u=dd>0?((b[i].x-x)*dx+(b[i].y-y)*dy)/dd:0;
        if(u<0)u=0;else if(u>1)u=1;
        float ex=x+u*dx-b[i].x,ey=y+u*dy-b[i].y;
        if(ex*ex+ey*ey<b[i].r2)return 1;
    }
    return 0;
}
#endif
