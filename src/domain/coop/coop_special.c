/* Three singleton encounter controllers: one room-owned clock, not one AI update per seat.
   No single-player mutable AI/catch logic, wallet, achievements, save or global input here. */
#include "coop/coop_special.h"
#include "coop/coop_closure.h"
#include "world_api.h"
#include "player_api.h"
#include "state.h"
#include "loop_private.h"
#include "monster_rules.h"
#include "ai_common.h"
#include "ai_steering.h"
#include "item_effects.h"
#include "vertical258.h"
#include "spider.h"
#include "sound_propagation.h"
#include "sound_event.h"
#include "tactical_256.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY
#define NCELLS (MAP_WIDTH*MAP_HEIGHT)
#define PI_F 3.14159265f
enum {PATROL, WARN, ACT, REST, SEARCH};
static float distance(float x,float y,float tx,float ty){return hypotf(x-tx,y-ty);}
static int living(const CoopPlayerState*p){return p->active&&(p->seat==COOP_SEAT_CONNECTED||(p->seat==COOP_SEAT_DISCONNECTED&&p->disconnectTimer>0))&&p->life==COOP_LIFE_ALIVE&&p->region==COOP_REGION_MAZE&&p->reviveProtectT<=0;}
static int visible(const CoopSpecialActor*a,const CoopPlayerState*p,float maxD){
    if(!living(p)||p->hiddenIn>=0||p->cabinBoothSlot>=0)return 0; /* never read hidden coordinates for sight */
    return distance(a->x,a->y,p->posX,p->posY)<=maxD&&AiVisualLOS(a->x,a->y,p->posX,p->posY)&&
           VerticalContact(a->x,a->y,p->posX,p->posY)&&!SegmentInSmoke(a->x,a->y,p->posX,p->posY);
}
const CoopSpecialActor*CoopSpecialView(int id){return CoopIsActive()&&(unsigned)id<COOP_SPECIAL_COUNT?&CoopWorld()->special.actor[id]:NULL;}
float CoopWardenWarnWindow(void){
    const CoopWorldState*w=CoopWorld();
    static const float factor[4]={.88f,.78f,.68f,.60f};
    return fmaxf(.7f,fmaxf(1,2-.12f*(w->floor-1))*factor[(unsigned)w->roster.tier&3]);
}
void CoopSpecialsBeginFloor(void){
    CoopSpecials*s=&CoopWorld()->special;memset(s,0,sizeof *s);
    for(int i=0;i<4;i++)s->previousHide[i]=-1;
    for(int i=0;i<3;i++)s->actor[i].target=s->actor[i].spot=-1;
    CoopSpecialActor*a=&s->actor[COOP_SPECIAL_SPIDER];
    if(SpiderCoopSeedPose(&a->x,&a->y)){a->active=1;a->lastX=a->x;a->lastY=a->y;}
}
static int openCell(int x,int y){return x>0&&y>0&&x<MAP_WIDTH-1&&y<MAP_HEIGHT-1&&!worldMap[y][x]&&!Blocked(x+.5f,y+.5f);}
static int floorPoint(float cx,float cy,float lo,float hi,float *x,float*y){
    int best=-1;float bd=1e12f;
    for(int v=0;v<NCELLS;v++){int a=v%MAP_WIDTH,b=v/MAP_WIDTH;float d=distance(cx,cy,a+.5f,b+.5f);
        if(d<lo||d>hi||d>=bd||!openCell(a,b))continue;
        bd=d;best=v;
    }
    if(best<0)return 0;
    *x=best%MAP_WIDTH+.5f;*y=best/MAP_WIDTH+.5f;return 1;
}
/* Cardinal routes use the same swept footprint as live movement. Once per retarget interval; no per-seat flood. */
static int route(float sx,float sy,float tx,float ty,int farthest,float *ox,float*oy){
    int ax=(int)sx,ay=(int)sy,bx=(int)tx,by=(int)ty;
    if(!AiAnchorCell(sx,sy,&ax,&ay)||(!farthest&&!AiAnchorCell(tx,ty,&bx,&by))||
       ax<1||ay<1||ax>=MAP_WIDTH-1||ay>=MAP_HEIGHT-1)return 0;
    short parent[NCELLS],q[NCELLS];memset(parent,0xff,sizeof parent);
    int start=ay*MAP_WIDTH+ax,goal=by*MAP_WIDTH+bx,head=0,n=1,found=-1;parent[start]=start;q[0]=(short)start;
    static const int dd[4][2]={{1,0},{0,1},{-1,0},{0,-1}};
    while(head<n){int p=q[head++],x=p%MAP_WIDTH,y=p/MAP_WIDTH;if(farthest||p==goal)found=p;if(!farthest&&p==goal)break;
        for(int i=0;i<4;i++){int xx=x+dd[i][0],yy=y+dd[i][1];if(xx<=0||yy<=0||xx>=MAP_WIDTH-1||yy>=MAP_HEIGHT-1)continue;
            int v=yy*MAP_WIDTH+xx;if(parent[v]!=-1||!openCell(xx,yy)||!AiLaneClear(x+.5f,y+.5f,xx+.5f,yy+.5f))continue;
            parent[v]=(short)p;q[n++]=(short)v;}
    }
    if(found<0)return 0;
    if(!farthest)while(found!=start&&parent[found]!=start)found=parent[found];
    *ox=found%MAP_WIDTH+.5f;*oy=found/MAP_WIDTH+.5f;return 1;
}
/* Spawn at a genuine short walking distance from the front of a locker. A thin
   partition can turn a visually adjacent tile into a disconnected/remote corridor. */
static int approachSpawn(float sx,float sy,float *ox,float *oy){
    int ax=(int)sx,ay=(int)sy;
    if(!AiAnchorCell(sx,sy,&ax,&ay)||ax<1||ay<1||ax>=MAP_WIDTH-1||ay>=MAP_HEIGHT-1)return 0;
    unsigned char depth[NCELLS];memset(depth,255,sizeof depth);
    short q[NCELLS];int start=ay*MAP_WIDTH+ax,n=1,head=0;depth[start]=0;q[0]=(short)start;
    static const int d[4][2]={{1,0},{0,1},{-1,0},{0,-1}};
    while(head<n){
        int p=q[head++],x=p%MAP_WIDTH,y=p/MAP_WIDTH;
        if(depth[p]>=5){*ox=x+.5f;*oy=y+.5f;return 1;}
        for(int i=0;i<4;i++){
            int xx=x+d[i][0],yy=y+d[i][1];if(xx<1||yy<1||xx>=MAP_WIDTH-1||yy>=MAP_HEIGHT-1)continue;
            int v=yy*MAP_WIDTH+xx;if(depth[v]!=255||!openCell(xx,yy)||!AiLaneClear(x+.5f,y+.5f,xx+.5f,yy+.5f))continue;
            depth[v]=depth[p]+1;q[n++]=(short)v;
        }
    }
    return 0;
}
static void move(CoopSpecialActor*a,float tx,float ty,float speed,float dt){
    if(MonsterInGlue(a->x,a->y))speed*=.45f;
    if(AiLaneClear(a->x,a->y,tx,ty)){a->wayX=tx;a->wayY=ty;a->navT=0;}
    else if((a->navT-=dt)<=0){a->navT=.45f;if(!route(a->x,a->y,tx,ty,0,&a->wayX,&a->wayY)){a->wayX=a->x;a->wayY=a->y;}}
    float d=distance(a->x,a->y,a->wayX,a->wayY);if(d<.01f)return;
    a->heading=atan2f(a->wayY-a->y,a->wayX-a->x);AIMoveToward(&a->x,&a->y,a->wayX,a->wayY,speed,fminf(dt,d/fmaxf(speed,.01f)));
}
static int pick(CoopWorldState*w,CoopSpecialActor*a,float range,int cone,float dt){
    float scores[4]={0};int best=-1;
    for(int i=0;i<4;i++){const CoopPlayerState*p=&w->players[i];if(!visible(a,p,range))continue;
        float dx=p->posX-a->x,dy=p->posY-a->y,d=hypotf(dx,dy);
        if(cone && d>.15f && (dx*cosf(a->heading)+dy*sinf(a->heading))/d<.60f)continue;
        scores[i]=1.f/(.4f+d);if(best<0||scores[i]>scores[best])best=i;
    }
    a->lockT=fmaxf(0,a->lockT-dt);int old=a->target;
    if((unsigned)old<4&&scores[old]>0&&(a->lockT>0||best<0||scores[best]<=1.30f*scores[old]))best=old;
    if(best>=0){if(old!=best)a->lockT=1.5f;
        a->lastX=w->players[best].posX;a->lastY=w->players[best].posY;}
    a->target=best;return best;
}
static int slots(const CoopWorldState *w){
    return w->aiDirector.activeChaserCap<=0 || w->aiDirector.activeChasers<w->aiDirector.activeChaserCap;
}
static void reserve(CoopWorldState*w){if(w->aiDirector.activeChasers<w->aiDirector.activeChaserCap)++w->aiDirector.activeChasers;}
static void warden(CoopWorldState*w,CoopSpecialActor*a,float dt){
    if(!a->active){
        if(!w->sharedBreakerOpen||w->floor<MonsterMinimumFloor(SPAWN_WARDEN)||w->pressureFixed1000*.00114f+(w->floor-1)*.85f<7)return;
        if(!floorPoint(exitX,exitY,.6f,3.8f,&a->x,&a->y))return;
        a->active=1;a->heading=atan2f(breaker.y-a->y,breaker.x-a->x);a->phase=PATROL;
    }
    a->cooldown=fmaxf(0,a->cooldown-dt);a->timer=fmaxf(0,a->timer-dt);
    if(a->phase==REST){if(a->timer<=0)a->phase=PATROL;return;}
    if(a->phase==SEARCH){ /* block only at the real portal and no more than twice per floor */
        if(a->timer<=0){a->phase=REST;a->timer=3;a->cooldown=35;}return;
    }
    int old=a->target,t=pick(w,a,8,1,dt);
    if(t>=0){
        if(a->phase!=WARN&&a->phase!=ACT){if(!slots(w))return;reserve(w);a->phase=WARN;a->timer=CoopWardenWarnWindow();}
        if(old>=0&&t!=old){a->phase=WARN;a->timer=CoopWardenWarnWindow();}
        if(a->phase==WARN&&a->timer<=0){a->phase=ACT;a->timer=5;}
        if(a->phase==ACT){move(a,a->lastX,a->lastY,2.15f,dt);
            if(distance(a->x,a->y,a->lastX,a->lastY)<1.10f){
                float px,py;CoopPlayerState*p=&w->players[t];
                if(route(p->posX,p->posY,0,0,1,&px,&py)){
                    CoopReleaseSeatActions(t);p->posX=px;p->posY=py;p->hiddenIn=p->cabinBoothSlot=-1;w->special.relocatedAt[t]=w->tickCount+1;
                }
                a->phase=REST;a->timer=3;
            }else if(a->timer<=0){a->phase=REST;a->timer=3;}
        }
    }else{
        if(a->phase==ACT||a->phase==WARN){a->phase=PATROL;a->timer=3;}
        if(a->timer>0){move(a,a->lastX,a->lastY,.7f,dt);return;}
        /* Only real propagated footsteps turn the guard toward a last-heard point. */
        for(int k=w->soundCount-1;k>=0;k--){const CoopSoundSample*s=&w->sounds[k];if(s->region!=COOP_REGION_MAZE||s->ttl<=0||s->sourcePlayerId<0||s->kind!=SK_WALK)continue;
            if(SoundReach(s->x,s->y,a->x,a->y,fminf(s->maxRadius,7))>0){a->lastX=s->x;a->lastY=s->y;a->timer=1.8f;break;}}
        if(a->timer<=0 && w->sharedBreakerOpen && a->blockCount<2 && a->cooldown<=0){
            int nearGate=0;for(int i=0;i<4;i++)if(visible(a,&w->players[i],4)&&distance(exitX,exitY,w->players[i].posX,w->players[i].posY)<2.2f)nearGate=1;
            if(nearGate){move(a,exitX,exitY,1.7f,dt);if(distance(a->x,a->y,exitX,exitY)<1.4f){a->phase=SEARCH;a->timer=18;a->blockCount++;}}
            else a->heading+=dt*.35f;
        }else a->heading+=dt*.35f;
    }
}
static void spider(CoopWorldState*w,CoopSpecialActor*a,float dt){
    if(!a->active)return;
    a->timer=fmaxf(0,a->timer-dt);
    if(a->phase==REST){if(a->timer<=0)a->phase=PATROL;return;}
    int old=a->target,t=pick(w,a,SPIDER_RANGE,0,dt);
    if(t<0){
        if(a->phase==WARN){a->phase=REST;a->timer=.35f;return;}
        if((a->life-=dt)<=0 && distance(a->x,a->y,a->lastX,a->lastY)<.8f){
            /* Quiet patrol keeps moving without fetching a hidden player's coordinates. */
            unsigned v=w->seed+(unsigned)w->floor*1879u+(unsigned)(++a->used)*2654435761u;
            for(int j=0;j<8;j++){v=v*1664525u+1013904223u;float x=floorf(a->x)+.5f+((int)((v>>8)%7)-3);
                float y=floorf(a->y)+.5f+((int)((v>>16)%7)-3);
                if(openCell((int)x,(int)y)&&AiLaneClear(a->x,a->y,x,y)){a->lastX=x;a->lastY=y;break;}}
            a->life=2;
        }
        move(a,a->lastX,a->lastY,SPIDER_MOVE_SPEED,dt);return;
    }
    if(a->phase!=WARN||t!=old){a->phase=WARN;a->timer=SPIDER_AIM_TIME;}
    a->heading=atan2f(a->lastY-a->y,a->lastX-a->x);
    if(a->timer<=0){
        /* The target can break LOS/hide during aim. Web is control, never HP/gold damage. */
        if(visible(a,&w->players[t],SPIDER_RANGE)){w->special.webRemain[t]=SPIDER_WEB_WINDOW;w->special.webElapsed[t]=0;}
        a->phase=REST;a->timer=SPIDER_COOLDOWN_TIME;
    }
}
static void scav(CoopWorldState*w,CoopSpecialActor*a,float dt){
    CoopSpecials*s=&w->special;a->cooldown=fmaxf(0,a->cooldown-dt);
    for(int i=0;i<4;i++){CoopPlayerState*p=&w->players[i];int h=living(p)?p->hiddenIn:-1;
        if(h>=0&&h<hideSpotCount&&h!=s->previousHide[i]){s->hideVisits[i]++;
            if(!a->active&&slots(w)&&a->cooldown<=0&&s->hideVisits[i]>=(w->roster.tier>=COOP_TIER_3?3:4)){
                /* Audit the interacted fixture, never sample the hidden player's real XY. */
                float hx=hideSpots[h].x,hy=hideSpots[h].y;
                const SpatialAnchor*anchor=SpatialAnchorFind(ANCHOR_HIDESPOT,h);
                if(anchor&&anchor->recess){hx=anchor->approachX;hy=anchor->approachY;}
                if(approachSpawn(hx,hy,&a->x,&a->y)){a->active=1;a->target=i;a->spot=h;a->phase=PATROL;a->life=25;a->timer=0;reserve(w);s->hideVisits[i]=0;}
            }}
        s->previousHide[i]=h;
    }
    if(!a->active)return;
    if((a->life-=dt)<=0 || (unsigned)a->spot>=(unsigned)hideSpotCount){a->active=0;a->cooldown=35;return;}
    int h=a->spot;float hx=hideSpots[h].x,hy=hideSpots[h].y,ax=hx,ay=hy;
    const SpatialAnchor*sa=SpatialAnchorFind(ANCHOR_HIDESPOT,h);if(sa&&sa->recess){ax=sa->approachX;ay=sa->approachY;}
    if(a->phase!=WARN){
        move(a,ax,ay,1.65f,dt);
        if(distance(a->x,a->y,ax,ay)<1.2f&&AiVisualLOS(a->x,a->y,ax,ay)){a->phase=WARN;a->timer=w->roster.tier>=COOP_TIER_3?3:1.5f;}
        return;
    }
    if((a->timer-=dt)>0)return;
    /* Query occupancy only at this physically reached fixture. Escape before the warning works. */
    for(int i=0;i<4;i++)if(living(&w->players[i])&&w->players[i].hiddenIn==h){
        if(!Env256FindEmergencyExitSpot(h,&ax,&ay)){a->timer=.2f;return;}
        CoopPlayerState*p=&w->players[i];CoopReleaseSeatActions(i);p->posX=ax;p->posY=ay;p->hiddenIn=-1;
        w->special.relocatedAt[i]=w->tickCount+1;
        CoopApplyPlayerDamage(i,fmaxf(1,p->sanity*.20f),1);
        w->special.slow[i]=2.5f;
    }
    hideSpots[h].broken=1;a->active=0;a->cooldown=35;
}
float CoopSpecialMoveFactor(int pid,unsigned edge){
    if((unsigned)pid>=4)return 1;
    CoopSpecials*s=&CoopWorld()->special;
    if(s->webRemain[pid]>0){
        if(edge&COOP_BTN_INTERACT)s->webRemain[pid]=fmaxf(fmaxf(0,SPIDER_WEB_MIN-s->webElapsed[pid]),s->webRemain[pid]-SPIDER_WEB_REDUCE);
        if(s->webRemain[pid]>0)return 0;
    }
    return s->slow[pid]>0?.70f:1;
}
int CoopSpecialCounterReady(int index,int pid,float window){
    CoopSpecialActor *a=&CoopWorld()->special.actor[index];
    return a->active && a->target==pid && a->phase==WARN && a->timer>0 && a->timer<=window;
}
void CoopSpecialWrench(int index,int kind,float push,float stun,float dx,float dy){
    CoopSpecialActor *a=&CoopWorld()->special.actor[index];
    if(!a->active)return;
    if(index==COOP_SPECIAL_WARDEN){
        if(a->phase==SEARCH)return; /* a post-seal barricade is never dispelled */
        push=fminf(push,kind==WRENCH_ACT_PERFECT?1.8f:1.f);
    }
    if(index==COOP_SPECIAL_SPIDER && kind!=WRENCH_ACT_LIGHT){ a->active=0;return;}
    for(float left=push;left>.001f;left-=.1f){
        float step=fminf(.1f,left),x=a->x+dx*step,y=a->y+dy*step;
        if(!AiLaneClear(a->x,a->y,x,y)||!openCell((int)x,(int)y))break;
        a->x=x;a->y=y;
    }
    a->staggerT=fmaxf(a->staggerT,stun);
    if(a->phase==WARN && (kind==WRENCH_ACT_PERFECT || index==COOP_SPECIAL_SPIDER)){
        a->phase=PATROL;a->timer=0;
    }
}
void CoopSpecialsTick(float dt){
    CoopWorldState*w=CoopWorld();if(!w->active||dt<=0)return;
    for(int i=0;i<4;i++){if(w->special.webRemain[i]>0){w->special.webElapsed[i]+=dt;w->special.webRemain[i]=fmaxf(0,w->special.webRemain[i]-dt);}
        w->special.slow[i]=fmaxf(0,w->special.slow[i]-dt);}
    for(int i=0;i<COOP_SPECIAL_COUNT;i++){
        CoopSpecialActor *a=&w->special.actor[i];
        if(a->staggerT>0){a->staggerT=fmaxf(0,a->staggerT-dt);continue;}
        if(i==COOP_SPECIAL_WARDEN)warden(w,a,dt);
        else if(i==COOP_SPECIAL_SPIDER)spider(w,a,dt);
        else scav(w,a,dt);
    }
}
