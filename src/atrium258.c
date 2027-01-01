#include "common.h"
#include "vertical258.h"
#include "world_api.h"
#include "player_api.h"
#include "environment_256.h"
#include "throwing.h"
#include "item_effects.h"
#include "state.h"
#include "airlock.h"
#include "map_rooms.h"
#include "spatial_anchor.h"

/* Project to the listener's deck only for sensory tests. Never feed the
   projected point to navigation, damage, item pickup or the economy. */
static int project(float sx,float sy,float tx,float ty,float *dx,float *dy){
    int a=VHDeck((int)sx,(int)sy),b=VHDeck((int)tx,(int)ty);
    int u,v,p,q;VHOffset(a,&u,&v);VHOffset(b,&p,&q);
    *dx=tx-sx+u-p;*dy=ty-sy+v-q;
    return abs(b-a);
}
static int inVoid(float x,float y,float edge){
    float lo=VHTriple()?6:10,hi=VHTriple()?11:14;
    return x>=lo+edge && x<hi-edge && y>=lo+edge && y<hi-edge;
}
/* Trace both faces of every 24 cm slab. The inner fixed step catches
   solid walls, window returns, smoke and curtains on the respective decks. */
static int DeckSight(float sx,float sy,float tx,float ty,float *distance,int optical){
    if(!VHOpen() || (optical&&!VHVolume()) || VerticalStair((int)sx,(int)sy) || VerticalStair((int)tx,(int)ty))return 0;
    float dx,dy;
    if(!project(sx,sy,tx,ty,&dx,&dy))return 0;
    int first=VHDeck((int)sx,(int)sy),last=VHDeck((int)tx,(int)ty),a,b;
    VHOffset(first,&a,&b);
    float x=sx-a,y=sy-b,dz=(last-first)*STORY_H,z=first*STORY_H+.72f;
    float dist=sqrtf(dx*dx+dy*dy+dz*dz);
    if(dist>18)return 0;
    for(int n=(first<last?first:last)+1;n<=(first>last?first:last);n++){
        float t=(n*STORY_H-z)/dz,t2=(n*STORY_H-.24f-z)/dz;
        if(!inVoid(x+t*dx,y+t*dy,.02f) || !inVoid(x+t2*dx,y+t2*dy,.02f))return 0;
    }
    int prev=-1,steps=(int)ceilf(dist*12);
    float px=0,py=0;
    for(int k=0;k<=steps;k++){
        float t=k/(float)steps,lx=x+t*dx,ly=y+t*dy;
        if(inVoid(lx,ly,0)){prev=-1;continue;}
        int deck=(int)((z+t*dz)/STORY_H);
        VHOffset(deck,&a,&b);
        float u=lx+a,v=ly+b;
        if(ShotBlocked(u,v) || VHDeck((int)u,(int)v)!=deck)return 0;
        if(optical && prev==deck && (SegmentInSmoke(px,py,u,v)||Env256SightBlockedBySteamOrCurtain(px,py,u,v)))return 0;
        prev=deck;px=u;py=v;
    }
    if(distance)*distance=dist;
    return 1;
}
int VHVisible(float sx,float sy,float tx,float ty,float *distance){return DeckSight(sx,sy,tx,ty,distance,1);}
/* 1 = open shaft, 2 = a single muffled slab, 0 = use normal path. */
int VHAudible(float sx,float sy,float tx,float ty,float *dx,float *dy){
    if(!VHOpen() || air.phase || VerticalStair((int)sx,(int)sy) || VerticalStair((int)tx,(int)ty))return 0;
    int apart=project(sx,sy,tx,ty,dx,dy);
    if(!apart)return 0;
    if(DeckSight(sx,sy,tx,ty,NULL,0))return 1;
    return apart==1 && (*dx)*(*dx)+(*dy)*(*dy)<25.f?2:0;
}
int VHFlightBlocked(float x,float y,float height){
    if(!isfinite(x) || !isfinite(y) || !isfinite(height) || x<0 || y<0 ||
       x>=MAP_WIDTH || y>=MAP_HEIGHT || ShotBlocked(x,y))return 1;
    if(height>1.46f)return 0; /* Air above the 1F floor in the open shaft. */
    if(SpatialSolidRecessCell((int)x,(int)y) || SpatialVaultFaceBlocks(x,y) ||
       Env256FlightBlocked(x,y,height))return 1;
    if(height>1.15f)return 0;
    for(int i=0;i<roomPropCount;i++){
        const RoomProp *p=&roomProps[i];
        if(!p->active || !p->blocks || (int)p->x!=(int)x || (int)p->y!=(int)y)continue;
        float top=fmaxf(.36f,fminf(1.15f,p->height*1.22f));
        if(height<=top)return 1;
    }
    return 0;
}
/* Ballistic coordinates are relative to the supporting deck, in world
   metres. Inside the shaft use 1F as the sole vertical reference. */
int VHFlight(float *x,float *y,float *z,float nx,float ny,float nz){
    int count=1+(int)(hypotf(nx-*x,ny-*y)*32.f+fabsf(nz-*z)*24.f);
    float dx=(nx-*x)/count,dy=(ny-*y)/count,dz=(nz-*z)/count;
    for(int i=0;i<count;i++){
        int a,b,deck=VHDeck((int)*x,(int)*y);
        VHOffset(deck,&a,&b);
        float u=*x+dx,v=*y+dy,h=*z+VerticalHeight(*x,*y)+dz;
        int inside=inVoid(*x-a,*y-b,0),next=inVoid(u-a,v-b,0);
        if(inside || next){
            if(h>=VHDeckCount()*STORY_H-.24f)return 0;
            int target=next?0:(int)fmaxf(0,floorf(h/STORY_H));
            if(target>=VHDeckCount())return 0;
            if(inside!=next){
                float rel=h-(inside?target:deck)*STORY_H;
                if(rel<0 || rel>1.46f)return 0;
                if((inside?target:deck)>0 && rel<VH_RAIL_TOP+.045f){
                    float lo=VHTriple()?6:10,hi=VHTriple()?11:14;
                    float localX=u-a,localY=v-b;
                    int endX=fminf(fabsf(localX-lo),fabsf(localX-hi))<
                             fminf(fabsf(localY-lo),fabsf(localY-hi));
                    float along=endX?localY:localX;
                    if(fabsf(rel-VH_RAIL_LOW)<.05f || rel>VH_RAIL_TOP-.045f ||
                       fabsf(2*along-roundf(2*along))<.09f)return 0;
                }
            }
            int p,q;VHOffset(target,&p,&q);
            u+=p-a;v+=q-b;
        }else if(h>VHCeiling(u,v))return 0;
        float localHeight=h-VerticalHeight(u,v);
        if(VHFlightBlocked(u,v,localHeight))return 0;
        *x=u;*y=v;*z=localHeight;
        if(*z<=0){*z=0;return 0;}
    }
    return 1;
}
