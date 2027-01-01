/* Physical fields from completed throws, separate from sight, footsteps, inventory and
 * single-player runtime. Slot identity is stable for both direct and remote renderers. */
#include "coop/coop_sim.h"
#include "coop/coop_session.h"
#include "item_effects.h"
#include "entity.h"
#include "world_api.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
static int Kind(int slot){return slot<4?0:slot<7?2:3;}
int CoopFieldLand(int pid,int item,CoopRegion region,float x,float y){
    if((unsigned)pid>=COOP_MAX_PLAYERS || (item!=0&&item!=2&&item!=3) ||
       (region!=COOP_REGION_MAZE && region!=COOP_REGION_AIRLOCK_EAST) || !isfinite(x) || !isfinite(y))return 0;
    int lo=item==0?0:item==2?4:7,hi=item==0?4:item==2?7:9,best=lo;
    CoopWorldState *w=CoopWorld();
    for(int i=lo;i<hi;i++){if(w->fields[i].ttl<=0){best=i;break;}if(w->fields[i].ttl<w->fields[best].ttl)best=i;}
    w->fields[best]=(CoopField){pid,region,x,y,item==0?FLARE_LIFE_SECONDS:item==2?SmokeLifetimeMax():12.f};
    CoopFieldsProjectNative();return 1;
}
int CoopFieldView(int slot,CoopRegion r,int *item,float *x,float *y,float *radius,float *ttl){
    if((unsigned)slot>=COOP_FIELD_SLOTS)return 0;
    const CoopField *f=&CoopWorld()->fields[slot];
    if(f->ttl<=0 || f->region!=r)return 0;
    int k=Kind(slot);float rad=k==0?FLARE_HEAL_RADIUS:GLUE_RADIUS;
    if(k==2){SmokeCloud cloud={.x=f->x,.y=f->y,.active=1,.life=f->ttl};rad=SmokeCloudRadius(&cloud);}
    if(item)*item=k;
    if(x)*x=f->x;
    if(y)*y=f->y;
    if(radius)*radius=rad;
    if(ttl)*ttl=f->ttl;
    return 1;
}
void CoopFieldsProjectNative(void){
    if(!CoopIsActive())return;
    const CoopWorldState *w=CoopWorld();
    for(int i=0;i<COOP_FIELD_SLOTS;i++){
        const CoopField *f=&w->fields[i];int on=f->ttl>0 && f->region==COOP_REGION_MAZE;
        if(i<4)thrown[i]=(Thrown){.active=on,.type=0,.x=f->x,.y=f->y,.z=0,.life=f->ttl};
        else if(i<7)smokes[i-4]=(SmokeCloud){.active=on,.x=f->x,.y=f->y,.life=f->ttl};
        else glues[i-7]=(GlueZone){.active=on,.x=f->x,.y=f->y,.life=f->ttl};
    }
}
void CoopFieldsTick(float dt){
    CoopWorldState *w=CoopWorld();
    for(int i=0;i<COOP_MAX_PLAYERS;i++){
        CoopPlayerState *p=&w->players[i];
        if(!p->active || p->seat==COOP_SEAT_EXTRACTED || p->seat==COOP_SEAT_MIA ||
           p->life!=COOP_LIFE_ALIVE || w->flareHealed[i]>=FLARE_HEAL_FLOOR_BUDGET)continue;
        float x=p->region==COOP_REGION_MAZE?p->posX:p->airX,y=p->region==COOP_REGION_MAZE?p->posY:p->airY;
        float rem=0;
        for(int j=0;j<4;j++){
            const CoopField *f=&w->fields[j];float window=f->ttl-(FLARE_LIFE_SECONDS-FLARE_HEAL_SECONDS);
            if(f->region==p->region && window>0 && hypotf(f->x-x,f->y-y)<=FLARE_HEAL_RADIUS &&
               (f->region!=COOP_REGION_MAZE || HasLOS(x,y,f->x,f->y)))rem=fmaxf(rem,window);
        }
        float amount=fminf(FLARE_HEAL_RATE*fminf(dt,rem),FLARE_HEAL_FLOOR_BUDGET-w->flareHealed[i]);
        float next=fminf(p->sanityMax,p->sanity+amount);
        w->flareHealed[i]+=fmaxf(0,next-p->sanity);p->sanity=next;
    }
    for(int i=0;i<COOP_FIELD_SLOTS;i++)w->fields[i].ttl=fmaxf(0,w->fields[i].ttl-dt);
    CoopFieldsProjectNative();
}
int CoopFieldBlocksSight(CoopRegion r,float x,float y,float tx,float ty){
    if(r==COOP_REGION_MAZE)return SegmentInSmoke(x,y,tx,ty);
    float dx=tx-x,dy=ty-y,len=dx*dx+dy*dy;
    for(int i=4;i<7;i++){
        const CoopField *f=&CoopWorld()->fields[i];if(f->region!=r || f->ttl<=0)continue;
        SmokeCloud c={.x=f->x,.y=f->y,.active=1,.life=f->ttl};
        float rad=SmokeCloudRadius(&c);if(rad<=.01f)continue;
        float t=len>.00001f?fmaxf(0,fminf(1,((f->x-x)*dx+(f->y-y)*dy)/len)):0.f;
        float d=hypotf(x+t*dx-f->x,y+t*dy-f->y);
        if(SmokeCloudDensity(&c)*fminf(1,fmaxf(0,(rad-d)/.45f))>=SMOKE256_VISION_THRESHOLD)return 1;
    }
    return 0;
}
float CoopFieldPace(CoopRegion region,int family,float x,float y){
    for(int i=7;i<9;i++){
        const CoopField *f=&CoopWorld()->fields[i];if(f->region!=region || f->ttl<=0)continue;
        if(hypotf(x-f->x,y-f->y)<=GLUE_RADIUS+GLUE_BODY_PAD &&
          (region!=COOP_REGION_MAZE || HasLOS(x,y,f->x,f->y)))return family==0?.60f:family==1?.55f:.40f;
    }return 1.f;
}
