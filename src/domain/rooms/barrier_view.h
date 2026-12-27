/* The player and every navigation path consume the same live hard shapes.
   Layouts before 257 retain their historical disc representation. */
#ifndef CANITY_ROOM_BARRIER_VIEW_H
#define CANITY_ROOM_BARRIER_VIEW_H
#include "environment_256.h"
#include "config_256.h"
#include "barrier_geometry.h"
#include "world_api.h"
#include "map_rooms.h"

typedef struct {float x,y,r2; int rectangular; EnvBarrierGeometry g;} RoomBarrierShape;
static inline int RoomBarrierNewLayout(void){return g_c256.mapGenVersion>=CANITY_MAPGEN_256_ALCOVE;}

static inline int RoomPointInRectangle(const EnvBarrierGeometry *g,float x,float y,float padding){
    float dx=x-g->x,dy=y-g->y;
    float pad=padding*(fabsf(g->axisX)+fabsf(g->axisY));
    return fabsf(dx*g->axisX+dy*g->axisY)<=g->halfWidth+pad &&
           fabsf(dx*g->axisY-dy*g->axisX)<=g->halfDepth+pad;
}
/* Slab intersection in the actual panel's local basis. Padding expands the
   rectangle by the shared square actor footprint; zero is an optical ray. */
static inline int RoomRectangleCutsLane(const EnvBarrierGeometry *g,float x,float y,float a,float c,float padding){
    float pad=padding*(fabsf(g->axisX)+fabsf(g->axisY));
    float sx=x-g->x,sy=y-g->y,dx=a-x,dy=c-y;
    float origin[2]={sx*g->axisX+sy*g->axisY,sx*g->axisY-sy*g->axisX};
    float delta[2]={dx*g->axisX+dy*g->axisY,dx*g->axisY-dy*g->axisX};
    float ext[2]={g->halfWidth+pad,g->halfDepth+pad},lo=0,hi=1;
    for(int i=0;i<2;i++){
        if(fabsf(delta[i])<.000001f){if(fabsf(origin[i])>ext[i])return 0;continue;}
        float u=(-ext[i]-origin[i])/delta[i],v=(ext[i]-origin[i])/delta[i];
        lo=fmaxf(lo,fminf(u,v));hi=fminf(hi,fmaxf(u,v));
        if(lo>hi)return 0;
    }
    return 1;
}
/* A soft partition obscures only sight that crosses the fabric, never a
   same-side ray parallel to the length of the curtain. */
static inline int RoomCurtainCutsSight(const EnvBarrierGeometry *g,float x,float y,float a,float c){
    float sx=x-g->x,sy=y-g->y,ex=a-g->x,ey=c-g->y;
    float n0=sx*g->axisY-sy*g->axisX,n1=ex*g->axisY-ey*g->axisX;
    if(n0*n1>0 || fabsf(n0-n1)<.000001f)return 0;
    float t=n0/(n0-n1);
    float u=(sx+(ex-sx)*t)*g->axisX+(sy+(ey-sy)*t)*g->axisY;
    return fabsf(u)<=g->halfWidth;
}
static inline int RoomBarrierFromObject(const EnvWorldObject *o,RoomBarrierShape *b){
    if(!o||!o->active)return 0;
    if(o->kind==ENV_OBJ_MOVABLE_SHELF){*b=(RoomBarrierShape){.x=o->x,.y=o->y,.r2=.36f};return 1;}
    if(o->kind!=ENV_OBJ_ROLL_SHUTTER||!o->state||o->timer<=0)return 0;
    *b=(RoomBarrierShape){.x=o->x,.y=o->y,.r2=.49f};
    if(RoomBarrierNewLayout() && Env256BarrierGeometry(o,&b->g)){b->rectangular=1;b->x=b->g.x;b->y=b->g.y;}
    return 1;
}
static inline int RoomBarrierContains(const RoomBarrierShape *b,float x,float y){
    if(b->rectangular)return RoomPointInRectangle(&b->g,x,y,PLAYER_RADIUS);
    float dx=x-b->x,dy=y-b->y;
    return dx*dx+dy*dy<b->r2;
}
static inline int RoomBarriersForNavigation(RoomBarrierShape *out){
    if(!CanityRules256Active())return 0;
    float x,y;int n=0;
    if(Env256SealPosition(&x,&y))out[n++]=(RoomBarrierShape){.x=x,.y=y,.r2=.64f};
    int count=Env256WorldObjectCount();
    for(int i=0;i<count;++i)if(RoomBarrierFromObject(Env256WorldObjectAt(i),out+n))++n;
    return n;
}
static inline int RoomBarriersCutLane(const RoomBarrierShape *b,int count,float x,float y,float a,float c){
    float dx=a-x,dy=c-y,dd=dx*dx+dy*dy;
    for(int i=0;i<count;i++){
        if(b[i].rectangular){
            if(RoomRectangleCutsLane(&b[i].g,x,y,a,c,PLAYER_RADIUS))return 1;
            continue;
        }
        float u=dd>0?((b[i].x-x)*dx+(b[i].y-y)*dy)/dd:0;
        if(u<0)u=0;else if(u>1)u=1;
        float ex=x+u*dx-b[i].x,ey=y+u*dy-b[i].y;
        if(ex*ex+ey*ey<b[i].r2)return 1;
    }
    return 0;
}
/* Reuse a once-per-BFS snapshot of the dynamic shapes, avoiding fixture
   registry scans per node. Do not change historical distance fields. */
static inline int RoomNewNavEdgeOpen(const RoomBarrierShape *b,int n,int x,int y,int a,int c){
    if(!RoomBarrierNewLayout())return 1;
    if(PropBlocksAt(a,c))return 0;
    return !RoomBarriersCutLane(b,n,x+.5f,y+.5f,a+.5f,c+.5f);
}
#endif
