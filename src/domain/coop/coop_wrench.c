/* Seat-owned wrench: V first resolves an actual reachable rescue. No solo player,
 * equipment, achievement, camera, or input globals are read to apply a strike. */
#include "coop/coop_closure.h"
#include "coop/coop_session.h"
#include "coop/coop_sim.h"
#include "coop/coop_special.h"
#include "tactical_256.h"
#include "entity.h"
#include "state.h"
#include "world_api.h"
#include "vertical258.h"
#include "environment_256.h"
#include "ai_steering.h"
#include "station_geometry_p6.h"
#include "sound_event.h"
#define CANITY_C_HEADERS_ONLY
#include "common.h"
#undef CANITY_C_HEADERS_ONLY

enum { LIGHT=MON_HUNTER_MAX, THIEF=LIGHT+LIGHTBEAST_MAX, SPECIAL=THIEF+1, END=SPECIAL+COOP_SPECIAL_COUNT };
typedef struct { float x,y; CoopRegion region; Monster *m; } Contact;
static int lookup(CoopWorldState*w,int n,Contact*c){
    *c=(Contact){.region=COOP_REGION_MAZE};
    if(n<THIEF){
        if(n<LIGHT){
            c->m=&monHunters[n];
            if(w->hunterCabinMask&(1u<<n))c->region=COOP_REGION_AIRLOCK_EAST;
        }else c->m=&lightBeasts[n-LIGHT];
        c->x=c->m->x;c->y=c->m->y;return c->m->active;
    }
    if(n==THIEF){if(!CollectorActive())return 0;c->x=CollectorX();c->y=CollectorY();return 1;}
    CoopSpecialActor*a=&w->special.actor[n-SPECIAL];
    c->x=a->x;c->y=a->y;return a->active;
}
static int inArc(const CoopPlayerState*p,const Contact*c,const WrenchActionSpec*s,float*ux,float*uy){
    if(p->region!=c->region)return 0;
    float x=p->region==COOP_REGION_MAZE?p->posX:p->airX,y=p->region==COOP_REGION_MAZE?p->posY:p->airY;
    float dx=c->x-x,dy=c->y-y,d=hypotf(dx,dy);
    if(d>s->range || (d>.001f && dx*p->dirX+dy*p->dirY<d*s->halfArcCos))return 0;
    if(p->region==COOP_REGION_MAZE){
        if(!VerticalContact(x,y,c->x,c->y)||!HasLOS(x,y,c->x,c->y)||Env256MovementSegmentBlocked(x,y,c->x,c->y))return 0;
    }else{
        for(int i=1;i<=16;i++)if(!AirP6FlightPointValid(x+dx*i/16,y+dy*i/16))return 0;
    }
    *ux=d>.001f?dx/d:p->dirX;*uy=d>.001f?dy/d:p->dirY;return 1;
}
static int imminent(CoopWorldState*w,int n,int pid,const Contact*c,float limit){
    if(n<LIGHT)return w->hunterWindupPid[n]==pid && w->hunterWindup[n]>0 && w->hunterWindup[n]<=limit;
    if(n<THIEF)return w->aiDirector.lightTargetPid[n-LIGHT]==pid && c->m->state==1 && c->m->hitCooldown<=0 &&
                              c->m->stateTimer>0 && c->m->stateTimer<=limit;
    return n>=SPECIAL && CoopSpecialCounterReady(n-SPECIAL,pid,limit);
}
static void deliver(int pid,int kind,int only,float scale){
    CoopWorldState*w=CoopWorld(); CoopPlayerState*p=&w->players[pid]; WrenchActionSpec spec;
    Tact256WrenchBaseSpec((WrenchActionKind)kind,0,&spec);
    /* Coop webs bind a player at a real position. Light swing can also free
     * reachable silk; never break a distant teammate's or another floor's web. */
    if(kind==WRENCH_ACT_LIGHT && p->region==COOP_REGION_MAZE)for(int i=0;i<COOP_MAX_PLAYERS;i++){
        CoopPlayerState *ally=&w->players[i];
        if(!ally->active||ally->region!=COOP_REGION_MAZE||w->special.webRemain[i]<=0)continue;
        Contact web={.x=ally->posX,.y=ally->posY,.region=COOP_REGION_MAZE};float x,y;
        if(inArc(p,&web,&spec,&x,&y))w->special.webRemain[i]=0;
    }
    for(int n=0;n<END;n++){
        Contact c; float dx,dy;
        if((only>=0&&only!=n)||!lookup(w,n,&c)||!inArc(p,&c,&spec,&dx,&dy))continue;
        float push=spec.knockback*scale, stun=spec.stun*scale*Tact256GenericCcTierMul((int)w->roster.tier);
        if(c.m){
            for(float left=push;left>.001f;left-=.1f){
                float step=fminf(.1f,left),x=c.m->x+step*dx,y=c.m->y+step*dy;
                if(c.region==COOP_REGION_MAZE){
                    if(Blocked(x,y)||!AiLaneClear(c.m->x,c.m->y,x,y))break;
                }else if(!AirP6EffectPointValid(x,y))break;
                c.m->x=x;c.m->y=y;
            }
            c.m->stun=fmaxf(c.m->stun,stun);
            if(n<LIGHT){w->hunterWindupPid[n]=-1;w->hunterWindup[n]=0;}
            else c.m->state=0;
        }else if(n==THIEF)CoopCollectorWrench(p->posX,p->posY,push,stun,kind!=WRENCH_ACT_LIGHT);
        else CoopSpecialWrench(n-SPECIAL,kind,push,stun,dx,dy);
    }
}
void CoopTickWrench(int pid,const CoopInputFrame*in,float dt){
    CoopWorldState*w=CoopWorld();CoopPlayerState*p=&w->players[pid];
    if(p->life!=COOP_LIFE_ALIVE||p->seat!=COOP_SEAT_CONNECTED||p->hiddenIn>=0||p->cabinBoothSlot>=0||p->menuOpen||p->revivingTargetPid>=0||p->dragTargetId>=0||in->focusLost){
        memset(&w->wrench[pid],0,sizeof w->wrench[pid]);return;
    }
    if(w->wrench[pid].pending>0 && (w->wrench[pid].pending-=dt)<=0){
        deliver(pid,w->wrench[pid].kind,-1,w->wrench[pid].scale);w->wrench[pid].pending=0;
    }
    if(in->buttons&COOP_BTN_WRENCH){
        if(p->wrenchCd<=0 && (w->wrench[pid].charge>0 || !(p->prevButtons&COOP_BTN_WRENCH)))
            w->wrench[pid].charge=fminf(.45f,w->wrench[pid].charge+dt);
        return;
    }
    if(w->wrench[pid].charge<=0)return;
    int kind=w->wrench[pid].charge>=.44999f?WRENCH_ACT_HEAVY:WRENCH_ACT_LIGHT,index=-1;
    w->wrench[pid].charge=0;
    WrenchActionSpec spec;Tact256WrenchBaseSpec(WRENCH_ACT_PERFECT,0,&spec);
    float limit=Tact256PerfectCounterWindow(1);
    for(int n=0;n<END;n++){
        Contact c;float dx,dy;
        if(lookup(w,n,&c) && imminent(w,n,pid,&c,limit) && inArc(p,&c,&spec,&dx,&dy)){
            kind=WRENCH_ACT_PERFECT;index=n;break;
        }
    }
    Tact256WrenchBaseSpec((WrenchActionKind)kind,0,&spec);
    float scale=p->stamina<spec.staminaCost?.55f:1.f;
    p->stamina=fmaxf(0,p->stamina-spec.staminaCost);p->staminaIdle=0;
    p->wrenchCd=spec.cooldown;p->wrenchFxT=WRENCH_SWING_TIME*1.9f;p->reviveProtectT=0;
    p->participatedFloor=1;
    float x=p->region==COOP_REGION_MAZE?p->posX:p->airX,y=p->region==COOP_REGION_MAZE?p->posY:p->airY;
    CoopSimEmitSound(pid,p->region,x,y,kind==WRENCH_ACT_LIGHT?24:35,kind==WRENCH_ACT_LIGHT?7:10,.65f,SK_IMPACT);
    if(index>=0)deliver(pid,kind,index,scale);
    else {w->wrench[pid].kind=kind;w->wrench[pid].scale=scale;w->wrench[pid].pending=WRENCH_SWING_TIME*.4f;}
}
