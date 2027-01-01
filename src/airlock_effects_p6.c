/* EAST-cabin effect ownership: no u/v is ever passed to an atlas query. */
#include "common.h"
#include "airlock_effects_p6.h"
#include "station_combat_p6.h"
#include "tactical_tools.h"
#include "tactical_256.h"
#include "progression.h"
#include "bench.h"
#include "protocol.h"
#include "phase.h"
#include "control_effect.h"
#include "player_api.h"
#include "world_api.h"
#include "entity.h"
#include "predatory_256.h"
#include "monster_evolution.h"
#include "threat_tier.h"
#include "skills.h"
#include "audio.h"
#include "wallet.h"
#include "throwing.h"
#include "item_effects.h"
#include "state.h"
#include "lang.h"
#include "bestiary.h"
#include "system_256.h"
#include "save.h"
#include "present_api.h"

static AirP6EffectWire fx;
#define Z_WEB 15u
#define Z_BAG 16u
static int sceneGeometry(void){return AirP6External()&&(air.phase==AIR_OUT||air.phase==AIR_ENTRY||air.phase==AIR_SEAL)&&AirGetDoor(0,NULL);}
static int sameOwner(void){return fx.floor==(uint32_t)currentLevel&&fx.seed==(uint32_t)roomSeedUsed&&fx.region==AIR_P6_EAST;}
static int sceneValid(void){return sceneGeometry()&&sameOwner();}
static int localOpen(void){return sceneGeometry()&&air.phase==AIR_ENTRY;}
/* An old room's effect must never be relabelled as a new door's local effect. */
static int prepareOwner(void){
    if(!sceneGeometry())return 0;
    if(!sameOwner()){
        AirP6EffectsReset();fx.version=AIR_P6_EFFECT_WIRE_VERSION;fx.floor=(uint32_t)currentLevel;
        fx.seed=(uint32_t)roomSeedUsed;fx.region=AIR_P6_EAST;
    }
    return 1;
}
static int on(uint32_t nodes,int id){return !!(nodes&(1u<<id));}
static int owns(int id){return on(protocolRun.nodes,id);}
static int within(float x,float y,float a,float b,float r){return r>0&&Dist2(x,y,a,b)<=r*r&&AirP6LocalClear(x,y,a,b);}
static int zoneCount(unsigned code){int n=0;for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++)n+=fx.zones[i].itemCode==code;return n;}
static int vacant(void){for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++)if(!fx.zones[i].itemCode)return i;return -1;}
static int newZone(unsigned code,float x,float y,float ttl,float radius,int limit){
    int slot=vacant(),old=-1;float t=1e9f;
    for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++)if(fx.zones[i].itemCode==code&&fx.zones[i].ttl<t){old=i;t=fx.zones[i].ttl;}
    if((limit>0&&zoneCount(code)>=limit)||(slot<0&&code!=Z_BAG))slot=old;
    if(slot<0||!AirP6LocalPosition(x,y))return -1;
    fx.zones[slot]=(AirP6EffectRecord){code,0,x,y,ttl,radius,0};return slot;
}
static void dropZone(int i){fx.zones[i]=(AirP6EffectRecord){0};}
static int localTarget(int id,float radius,float*x,float*y){
    return localOpen()&&AirP6LocalActor(id,x,y)&&within(air.x,air.y,*x,*y,radius);
}
static int aura(unsigned code,float x,float y){for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++){
    AirP6EffectRecord *z=&fx.zones[i];if(z->itemCode==code&&within(x,y,z->x,z->y,z->radius))return 1;}return 0;}
static int localPhaseSafe(float x,float y){
    if(!AirP6LocalPosition(x,y))return 0;
    for(int i=0;i<AIR_P6_EFFECT_ACTORS;i++){float a,b;if(AirP6LocalActor(i,&a,&b)&&Dist2(x,y,a,b)<.42f*.42f)return 0;}
    return 1;
}
static void note(const char* en,const char* zh){pickupMsg=Tr(en,zh);pickupMsgTimer=1.4f;uiDirty=1;}
/* A local sound affects the outside only via the actual open throat and its
   clear local ray. The projected source is a validated real maze point. */
static void soundLocal(float x,float y,float strength,int sfx){
    float mul=AirP6EffectNoise(x,y,0);if(air.phase)PlaySfx(sfx,.52f*mul);
    AirDoor d;if(!AirGetDoor(0,&d)||AirEntryOpening()<=0||!AirP6LocalClear(x,y,1.24f,2.5f))return;
    float wx=d.x-.28f*d.nx,wy=d.y-.28f*d.ny;
    if(Blocked(wx,wy))return;
    MakeNoise(wx,wy,strength*mul*AirEntryOpening()*.65f/(1.f+.22f*hypotf(x-1.f,y-2.5f)));
}
#ifndef CANITY_WEB
#include "coop/coop_session.h"
#include "coop/coop_sim.h"
#endif
int AirP6EffectAt(int slot,int *item,float *x,float*y,float*radius,float*ttl){
#ifndef CANITY_WEB
    if(CoopIsActive() && (unsigned)slot<COOP_FIELD_SLOTS)return CoopFieldView(slot,COOP_REGION_AIRLOCK_EAST,item,x,y,radius,ttl);
#endif
    if(!sceneValid()||(unsigned)slot>=AIR_P6_EFFECT_LIMIT||!fx.zones[slot].itemCode)return 0;
    const AirP6EffectRecord*z=&fx.zones[slot];if(item)*item=(int)z->itemCode-1;if(x)*x=z->x;if(y)*y=z->y;if(ttl)*ttl=z->ttl;
    float r=z->radius;
    if(z->itemCode==3){SmokeCloud c={z->x,z->y,z->ttl,1};r=SmokeCloudRadius(&c);}
    if(z->itemCode==5){float age=fmaxf(0,5.f-z->ttl);r=7.f*fminf(3.f,floorf(age/.8f)+1.f)/3.f;}
    if(z->itemCode==6&&!(z->flags&1))r=0;
    if(radius)*radius=r;
    return 1;
}
int AirP6RoleAt(int *role,float*x,float*y,float*dx,float*dy,float*ttl){
    AirP6RoleRecord*r=&fx.role;if(!sceneValid()||!r->role||(r->ttl<=0&&r->tail<=0))return 0;
    if(role)*role=(int)r->role;
    if(x)*x=r->x;
    if(y)*y=r->y;
    if(dx)*dx=r->dx;
    if(dy)*dy=r->dy;
    if(ttl)*ttl=r->ttl>0?r->ttl:r->tail;
    return 1;
}
int AirP6RoleLocalActive(void){return sceneValid()&&fx.role.role!=0;}
float AirP6RoleRemaining(void){return AirP6RoleLocalActive()?fx.role.ttl:0;}
int AirP6RoleActivate(int role,float duration,float *tx,float*ty){
    if(!localOpen()||(role!=1&&role!=2)||!isfinite(duration)||duration<=0||!prepareOwner())return 0;
    for(float d=1.5f;d>=.5f;d-=.25f){float x=air.x+dirX*d,y=air.y+dirY*d;
        if(!AirP6LocalPosition(x,y)||!AirP6LocalClear(air.x,air.y,x,y))continue;
        memset(&fx.role,0,sizeof fx.role);fx.role.role=(uint32_t)role;fx.role.x=x;fx.role.y=y;fx.role.dx=dirX;fx.role.dy=dirY;fx.role.ttl=duration;
        if(tx)*tx=x;
        if(ty)*ty=y;
        return 1;
    }return 0;
}
int AirP6PhaseAt(float*x,float*y){if(!sceneValid()||!fx.phasePlaced)return 0;if(x)*x=fx.phaseX;if(y)*y=fx.phaseY;return 1;}
void AirP6EffectClearPhasePlacement(void){
    if(fx.phaseCast>0)Tact256PhaseCancelCast();
    fx.phasePlaced=0;fx.phaseX=fx.phaseY=fx.phaseCast=0;
}
int AirP6EffectRevealAt(float x,float y,int item){
    if(!sceneValid()||item!=14)return 0;
    return aura(12,x,y); /* actual web revealed only by same-region dust */
}
int AirP6EchoActor(int id){
    float x,y;if(!sceneValid()||!AirP6LocalActor(id,&x,&y))return 0;
    for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++)if(fx.zones[i].itemCode==5){float r;
        if(AirP6EffectAt(i,NULL,NULL,NULL,&r,NULL)&&within(x,y,fx.zones[i].x,fx.zones[i].y,r))return 1;}
    return 0;
}
static int activeFX(void){if(fx.phasePlaced||fx.role.role)return 1;for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++)if(fx.zones[i].itemCode)return 1;return 0;}
void AirP6EffectsReset(void){if(fx.phaseCast>0)Tact256PhaseCancelCast();memset(&fx,0,sizeof fx);}
/* A proposed fracture clears phase placement during generation. If rejected,
   restore the exact local wire after the old socket and seed are restored. */
void AirP6EffectCollapseJournal(int restore){
    static AirP6EffectWire prior;
    if(!restore){prior=fx;return;}
    fx=prior;
    if(sceneValid()&&fx.phaseCast>0&&!Tact256RestorePhaseCast(fx.phaseCast))fx.phaseCast=0;
}
int AirP6EffectCapture(AirP6EffectWire*w){
    if(!w)return 0;
    memset(w,0,sizeof *w);
    if(!sceneValid()||!activeFX())return 0;
    *w=fx;return 1;
}
int AirP6EffectRestore(const AirP6EffectWire*w){
    AirP6EffectsReset();if(!w)return 1;
    if(!sceneGeometry()||!AirP6EffectValidate(w)||w->floor!=(uint32_t)currentLevel||w->seed!=(uint32_t)roomSeedUsed||w->region!=AIR_P6_EAST)return 0;
    for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++)if(w->zones[i].itemCode&&!AirP6LocalPosition(w->zones[i].x,w->zones[i].y))return 0;
    if(w->role.role&&(!AirP6LocalPosition(w->role.x,w->role.y)||w->role.role!=(uint32_t)protocolRun.role))return 0;
    if(w->phasePlaced&&!AirP6LocalPosition(w->phaseX,w->phaseY))return 0;
    fx=*w;
    if(fx.phaseCast>0){
        if(!localOpen()||!phaseOwned||phaseCharges<=0||!Tact256RestorePhaseCast(fx.phaseCast)){
            fx.phaseCast=0;Tact256PhaseCancelCast(); /* invalid region cast is cancelled, anchor retained */
        }
    }
    return 1;
}
float AirP6EffectNoise(float x,float y,int footstep){
    if(!sceneValid())return 1;
    float mul=footstep?.10f:.25f;
    if(aura(8,x,y))return mul;
    int first=-1,last=-1,rank=SkillClampRank(SK_QUIET,skillRank[SK_QUIET]);
    if(rank>0){for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++)if(fx.zones[i].itemCode==8){if(first<0)first=i;else last=i;}}
    if(first>=0&&last>=0){const AirP6EffectRecord*a=&fx.zones[first],*b=&fx.zones[last];float dx=b->x-a->x,dy=b->y-a->y,d=dx*dx+dy*dy,max=4.f+rank*2.f;
        if(d>.01f&&d<=max*max&&AirP6LocalClear(a->x,a->y,b->x,b->y)){float t=fminf(1,fmaxf(0,((x-a->x)*dx+(y-a->y)*dy)/d));float tx=a->x+t*dx,ty=a->y+t*dy;if(within(x,y,tx,ty,.65f))return mul;}}
    return 1;
}
float AirP6EffectSmoke(float x,float y,float tx,float ty){
    if(!sceneValid())return 0;
    float d=hypotf(tx-x,ty-y),best=0;int n=1+(int)ceilf(d/.25f);
    for(int q=0;q<=n;q++){float px=x+(tx-x)*q/n,py=y+(ty-y)*q/n;
        for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++){const AirP6EffectRecord*z=&fx.zones[i];if(z->itemCode!=3)continue;
            SmokeCloud c={z->x,z->y,z->ttl,1};float r=SmokeCloudRadius(&c),dist=hypotf(px-z->x,py-z->y);
            if(r>0&&dist<r&&AirP6LocalClear(z->x,z->y,px,py))best=fmaxf(best,SmokeCloudDensity(&c)*fminf(1,(r-dist)/fminf(.35f,r)));}}
    return best;
}
float AirP6EffectSpeed(int id,float x,float y){
    if(!sceneValid())return 1;
    static const float glue[]={.60f,.60f,.60f,.55f,.55f,.80f,.75f,.70f,.40f,.45f};
    float v=aura(4,x,y)?(id<0?.85f:(unsigned)id<AIR_P6_EFFECT_ACTORS?glue[id]:.60f):1;
    if((unsigned)id<AIR_P6_EFFECT_ACTORS&&fx.role.role==1&&fx.role.slow[id]>0)v=fminf(v,owns(3)?.50f:.60f);
    return v;
}
int AirP6EffectWebAt(float x,float y){if(!sceneValid()||aura(10,x,y))return 0;return aura(Z_WEB,x,y);}
void AirP6EffectSpawnWeb(float x,float y,float ttl){if(prepareOwner()&&!aura(10,x,y))newZone(Z_WEB,x,y,ttl,.65f,3);}
static int nearestWeb(float*x,float*y){float best=25;int hit=-1;
    for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++){AirP6EffectRecord*z=&fx.zones[i];float d=Dist2(air.x,air.y,z->x,z->y);if(z->itemCode==Z_WEB&&d<=best&&within(air.x,air.y,z->x,z->y,5.f)&&(z->x-air.x)*dirX+(z->y-air.y)*dirY>=sqrtf(d)*.6f){best=d;hit=i;*x=z->x;*y=z->y;}}return hit;
}
static int localJam(float x,float y,float r){
    float a,b;if(!AirP6LocalActor(5,&a,&b)||!within(x,y,a,b,r))return 0;
    EvoActor*e=&evolution.actors[EVO_WARDEN];float scale=Pred256ControlScale(EVO_WARDEN,PRED_CC_JAM);
    if(e->resist>0||scale<=0)return -1;
    float d=ProgressionToolValue(PG_JAM_TIME)*scale;e->resist=18;e->signal=d;e->flags|=8;
    if(e->phase==2||e->phase==3){e->phase=0;e->flags|=2;EvolutionRelease(EVO_WARDEN);}e->aux=0;
    Pred256ControlRecord(EVO_WARDEN,PRED_CC_JAM,d);Pred256SetWardenScanning(0);Pred256ReleaseSpecial(EVO_WARDEN);Pred256SetAction(EVO_WARDEN,PRED_ACT_STAGGER,d);
    AirP6InterruptLocal(5,d);Sys256DossierCounterActor(EVO_WARDEN,BST_COUNTER_PULSE);return 1;
}
int AirP6EffectCanUse(int item){
    if(!localOpen()||item<0||item>=14||!prepareOwner())return 0;
    if(item==6)return !fx.phaseCast&&(phaseOwned?phaseCharges>0:phaseBeacons>0);
    float x,y;
    if(item==9)return ControlCurrent()==CTRL_SPIDER_WEB||nearestWeb(&x,&y)>=0;
    if(item==10)return vacant()>=0&&localTarget(8,ProgressionToolValue(PG_TETHER_RANGE),&x,&y)&&CollectorMagneticLocal(0)>0;
    if(item==12)return localTarget(7,ProgressionToolValue(PG_TRACE_RANGE),&x,&y)&&Pred256ScavAlert()>0&&Pred256ScavAlert()<100;
    if(item==7&&zoneCount(8)>=2)return 0;
    return item==1||vacant()>=0||zoneCount((unsigned)item+1)>0;
}
int AirP6EffectDirect(int item,float charge){
    (void)charge;if(item!=9&&item!=10&&item!=12)return -1;
    if(!AirP6EffectCanUse(item))return 0;
    float x,y;
    if(item==9){if(ControlCurrent()==CTRL_SPIDER_WEB&&ControlUseSolvent(ProgressionToolValue(PG_SOLVENT_TIME))){Sys256DossierCounterType(BST_ID_SPIDER,BST_COUNTER_SOLVENT);return 1;}
        if(nearestWeb(&x,&y)<0)return 0;
        if(Dist2(air.x,air.y,x,y)>6.25f)return -1;
        AirP6EffectImpact(9,x,y,charge,0);return 1;}
    if(item==10){if(!localTarget(8,ProgressionToolValue(PG_TETHER_RANGE),&x,&y))return 0;
        int slot=vacant(),amt=CollectorMagneticLocal(0);if(slot<0||amt<=0)return 0;
        /* Bag lies at actual local target, using the same ownership commit.
           Never credit immediately or materialize an atlas bag at u/v. */
        fx.zones[slot]=(AirP6EffectRecord){Z_BAG,(uint32_t)amt,x,y,1,.5f,0};
        if(CollectorMagneticLocal(1)!=amt){dropZone(slot);return 0;}
        AirP6InterruptLocal(8,1.2f);Sys256DossierCounterActor(EVO_COLLECTOR,BST_COUNTER_MAGNET);return 1;}
    if(item==12){if(!localTarget(7,ProgressionToolValue(PG_TRACE_RANGE),&x,&y))return 0;
        if(Pred256ScavAlert()<=0||Pred256ScavAlert()>=100)return 0;
        Pred256ScavSetAlertForTest(Pred256ScavAlert()-25.f);Tact256TriggerTraceSuppress(8.f);Sys256DossierCounterType(BST_ID_SCAVENGER,BST_COUNTER_ERASER);return 1;}
    return 0;
}
int AirP6EffectInteract(void){
    if(!localOpen()||!sceneValid())return 0;
    int hit=-1;float bd=1.3f*1.3f;
    for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++){AirP6EffectRecord*z=&fx.zones[i];float d=Dist2(air.x,air.y,z->x,z->y);if(z->itemCode==Z_BAG&&d<=bd&&AirP6LocalClear(air.x,air.y,z->x,z->y)){bd=d;hit=i;}}
    if(hit<0)return 0;
    AirP6EffectRecord*z=&fx.zones[hit];int before=WalletRun();WalletAddRun((int)z->flags);int got=WalletRun()-before;
    if(got>0){CollectorRecordBountyPickup();if((uint32_t)got>=z->flags)dropZone(hit);else z->flags-=got;note("BAG RECOVERED","钱袋已收回");}return 1;
}
int AirP6EffectAbilityEdge(void){
    if(!localOpen()||!sceneValid())return 0;
    int hit=-1;float bd=1e9f;
    for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++){AirP6EffectRecord*z=&fx.zones[i];float d=Dist2(air.x,air.y,z->x,z->y);if(z->itemCode==6&&!(z->flags&1)&&d<bd&&AirP6LocalClear(air.x,air.y,z->x,z->y)){hit=i;bd=d;}}
    if(hit<0)return 0;
    fx.zones[hit].flags|=1;fx.zones[hit].aux=0;return 1;
}
int AirP6EffectPhaseEdge(void){
    if(!localOpen()||!sceneValid()||!fx.phasePlaced)return 0;
    if(!phaseOwned||phaseCharges<=0||!localPhaseSafe(fx.phaseX,fx.phaseY)||!Tact256PhaseStartCast()){note("BEACON OBSTRUCTED OR COOLING","信标受阻或冷却中");return 1;}
    fx.phaseCast=.8f;note("PHASE WARP CHARGING (0.8s)","相位充能中（0.8秒）");return 1;
}
void AirP6EffectImpact(int item,float x,float y,float charge,unsigned hitMask){
    (void)charge;if(item<0||item>=14||!AirP6LocalPosition(x,y)||!prepareOwner())return;
    int slot=-1;
    switch(item){
    case 0:newZone(1,x,y,FLARE_LIFE_SECONDS,FLARE_HEAL_RADIUS,MAX_THROWN);break;
    case 1: /* direct flight contact owned by station projectile, final near-ground contact here */
        for(int i=0;i<AIR_P6_EFFECT_ACTORS;i++){float a,b;if(!(hitMask&(1u<<i))&&AirP6LocalActor(i,&a,&b)&&within(x,y,a,b,1.5f))AirP6InterruptLocal(i,.35f);}
        soundLocal(x,y,Tact256StoneNoiseRadius(SURF_METAL),SFX_IMPACT);break;
    case 2:newZone(3,x,y,SmokeLifetimeMax(),SMOKE256_RADIUS,MAX_SMOKE);break;
    case 3:newZone(4,x,y,12.f,GLUE_RADIUS+GLUE_BODY_PAD,2);for(int i=0;i<AIR_P6_EFFECT_ACTORS;i++)if(hitMask&(1u<<i))AirP6InterruptLocal(i,2.f);break;
    case 4:newZone(5,x,y,5.f,7.f,1);break;
    case 5:slot=newZone(6,x,y,14.f,14.f,MAX_DECOY);if(slot>=0)fx.zones[slot].flags=4;break; /* 2 hits, initially folded */
    case 6:if(localPhaseSafe(x,y)&&((phaseOwned&&phaseCharges>0)||phaseBeacons>0)){if(!phaseOwned)PhaseGive();PhaseResetPlacement();fx.phasePlaced=1;fx.phaseX=x;fx.phaseY=y;fx.phaseCast=0;}break;
    case 7:if(zoneCount(8)<2)newZone(8,x,y,ProgressionToolValue(PG_DAMP_TIME),ProgressionToolValue(PG_DAMP_RADIUS),2);break;
    case 8:newZone(9,x,y,.5f,1.8f,1);for(int i=3;i<=4;i++){float a,b;if(!AirP6LocalActor(i,&a,&b)||!within(x,y,a,b,1.8f))continue;EvoActor*e=&evolution.actors[i];float scale=Pred256ControlScale(i,PRED_CC_BLIND);if(e->resist>0||scale<=0)continue;
        float d=(Tact256PrismBlindSeconds(CurrentRunThreatTier())+BenchTacticalBonus(BENCH_BLIND_TIME))*scale;e->resist=10;e->signal=d;e->flags|=8;e->phase=0;e->aux=e->timer=0;Pred256ControlRecord(i,PRED_CC_BLIND,d);Pred256ReleaseSpecial(i);Pred256SetAction(i,PRED_ACT_STAGGER,d);EvolutionRelease(i);AirP6InterruptLocal(i,d);Sys256DossierCounterActor(i,BST_COUNTER_PRISM);}break;
    case 9:for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++){AirP6EffectRecord*z=&fx.zones[i];if(z->itemCode==Z_WEB&&within(x,y,z->x,z->y,2.5f)){dropZone(i);Sys256DossierCounterType(BST_ID_SPIDER,BST_COUNTER_SOLVENT);}}newZone(10,x,y,6.f,2.5f,2);break;
    case 11:newZone(12,x,y,ProgressionToolValue(PG_DUST_TIME),1.8f,4);break;
    case 13:{float r=RunSkillOwned(IR_WIDEPULSE)?3.5f:3.f;newZone(14,x,y,.72f,r,1);int ok=localJam(x,y,r);if(ok<0)note("WARDEN RESISTS JAMMER","守门人抵抗干扰");soundLocal(x,y,16.f,SFX_POWER);break;}
    default:break; /* validated direct target uses, not fake landed effects */
    }
}
static void roleTick(float dt){
    AirP6RoleRecord*r=&fx.role;if(!r->role)return;
    for(int i=0;i<AIR_P6_EFFECT_ACTORS;i++)r->slow[i]=fmaxf(0,r->slow[i]-dt);
    if(r->ttl>0){r->ttl=fmaxf(0,r->ttl-dt);
        if(r->role==1&&r->ttl>0){for(int i=0;i<5;i++){float x,y;if((r->seen&(1u<<i))||!AirP6LocalActor(i,&x,&y)||!AirP6LocalClear(r->x,r->y,x,y))continue;
            float dx=x-r->x,dy=y-r->y,f=dx*r->dx+dy*r->dy;if(f<-.5f||f>(owns(7)?1.1f:.5f)||fabsf(dx*r->dy-dy*r->dx)>(owns(0)?1.75f:1.25f))continue;
            r->seen|=1u<<i;r->slow[i]=(owns(4)?2.8f:2.f)+((owns(6)&&!(r->flags&1))?.5f:0);if(!(r->flags&1)){r->flags|=1;if(owns(5))battery=fminf(BatteryMax(),battery+3);if(owns(8))r->ttl+=2;}}
            if(owns(9)&&!(r->flags&4)){float x,y;
                if(AirP6LocalActor(5,&x,&y)&&AirP6LocalClear(r->x,r->y,x,y)){
                    float dx=x-r->x,dy=y-r->y;
                    if(fabsf(dx*r->dx+dy*r->dy)<=.5f&&fabsf(dx*r->dy-dy*r->dx)<=1.75f&&localJam(r->x,r->y,2.5f)>0)r->flags|=4;
                }}
        }else if(r->role==2){int touch=0;
            for(int i=0;i<5;i++){float x,y;if(!AirP6LocalActor(i,&x,&y))continue;if(within(x,y,r->x,r->y,sqrtf(.18f)))touch=1;
                if(i<3){
                    int sees=localOpen()&&AirP6LocalClear(x,y,air.x,air.y);
                    if(sees)r->lost[i]=0;
                    else if(!(r->redirected&(1u<<i))){r->lost[i]=fminf(10,r->lost[i]+dt);
                        if(r->lost[i]>=.8f&&within(x,y,r->x,r->y,DECOY_SHOUT_R*AirP6EffectNoise(r->x,r->y,0)))r->redirected|=1u<<i;}
                }}
            if(touch)r->ttl=0;
            if(r->ttl>0){float step=fmaxf(0,fminf(dt*(owns(0)?1.6f:1.2f),(owns(0)?8.f:6.f)-r->travel));float x=r->x+r->dx*step,y=r->y+r->dy*step;
                if(!AirP6LocalPosition(x,y)&&owns(7)&&!(r->flags&2)){float sx=-r->dy,sy=r->dx;int sign=AirP6LocalPosition(r->x+sx*.5f,r->y+sy*.5f)?1:-1;
                    if(AirP6LocalPosition(r->x+sx*sign*.5f,r->y+sy*sign*.5f)){r->dx=sx*sign;r->dy=sy*sign;r->flags|=2;x=r->x+r->dx*step;y=r->y+r->dy*step;}}
                if(AirP6LocalPosition(x,y)&&AirP6LocalClear(r->x,r->y,x,y)){r->x=x;r->y=y;r->travel+=step;}
                r->beat=fmaxf(0,r->beat-dt);if(!r->beat){soundLocal(r->x,r->y,owns(4)?75:owns(3)?65:55,SFX_DECOY);r->beat=owns(3)?.5f:.6f;}}
        }
        if(r->ttl<=0&&r->role==2){if(owns(6))soundLocal(r->x,r->y,65,SFX_DECOY);r->tail=owns(8)?1.5f:owns(9)?2.f:0;if(owns(9)){r->dx=-dirY;r->dy=dirX;}}
    }else if(r->tail>0){r->tail=fmaxf(0,r->tail-dt);if(owns(9)){float x=r->x+r->dx*dt,y=r->y+r->dy*dt;if(AirP6LocalPosition(x,y)&&AirP6LocalClear(r->x,r->y,x,y)){r->x=x;r->y=y;}}}
    if(r->ttl<=0&&r->tail<=0){int slow=0;for(int i=0;i<AIR_P6_EFFECT_ACTORS;i++)slow|=r->slow[i]>0;if(!slow)memset(r,0,sizeof *r);}
}
int AirP6EffectTarget(int id,float x,float y,float*tx,float*ty){
    if(!sceneValid()||!tx||!ty||(unsigned)id>=AIR_P6_EFFECT_ACTORS)return 0;
    float best=1e9f;int found=0;
    if(id<=4){const AirP6RoleRecord*r=&fx.role;if(r->role==2&&((r->ttl>0&&((id<3&&(r->redirected&(1u<<id))&&r->lost[id]>=.8f)||(id>=3&&owns(5))))||(id>=3&&owns(5)&&owns(8)&&r->tail>0))&&within(x,y,r->x,r->y,id<3?DECOY_SHOUT_R:12.f)&&!(id>=3&&AirP6EffectSmoke(x,y,r->x,r->y)>=SMOKE256_VISION_THRESHOLD)){
            *tx=r->x;*ty=r->y;return 1;}
        for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++){AirP6EffectRecord*z=&fx.zones[i];if((z->itemCode==6&&(z->flags&1))||(z->itemCode==1&&id>=3)){
            float d=Dist2(x,y,z->x,z->y),range=z->itemCode==6?14.f:12.f;
            if(d<best&&within(x,y,z->x,z->y,range)&&!(id>=3&&AirP6EffectSmoke(x,y,z->x,z->y)>=SMOKE256_VISION_THRESHOLD)){
                best=d;*tx=z->x;*ty=z->y;found=1;}}}
        if(found)return 1;
        if(id>=3&&localOpen()&&AirP6EffectSmoke(x,y,air.x,air.y)>=SMOKE256_VISION_THRESHOLD){*tx=x;*ty=y;return 1;}
    }return 0;
}
void AirP6EffectTick(float dt){
    if(dt<=0||!isfinite(dt))return;
    if(!sceneValid()){AirP6EffectsReset();return;}
    float heal=0,closest=1e9f;roleTick(dt);
    for(int i=0;i<AIR_P6_EFFECT_ACTORS;i++)fx.contact[i]=fmaxf(0,fx.contact[i]-dt);
    for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++){AirP6EffectRecord*z=&fx.zones[i];if(!z->itemCode||z->itemCode==Z_BAG)continue;
        if(z->itemCode==1&&localOpen()&&within(air.x,air.y,z->x,z->y,FLARE_HEAL_RADIUS)){float t=FLARE_HEAL_SECONDS-(FLARE_LIFE_SECONDS-z->ttl),d=Dist2(air.x,air.y,z->x,z->y);if(t>0&&d<closest){closest=d;heal=t;}}
        z->ttl=fmaxf(0,z->ttl-dt);if(z->ttl<=0){dropZone(i);continue;}
        if(z->itemCode==6&&(z->flags&1)){z->aux=fmaxf(0,z->aux-dt);if(!z->aux){int stage=Tact256DecoyStage(14.f-z->ttl);soundLocal(z->x,z->y,14.f*(stage==2?1.15f:stage==1?.85f:1.f),stage==0||stage==2?SFX_STEP:SFX_DECOY);z->aux=DECOY_SHOUT_EVERY;}}
        if(z->itemCode==6){for(int j=0;j<AIR_P6_EFFECT_ACTORS;j++){float x,y;if(!AirP6LocalActor(j,&x,&y)||fx.contact[j]>0||!within(x,y,z->x,z->y,.7f))continue;
            fx.contact[j]=.55f;unsigned hp=z->flags>>1;if(hp<=1){dropZone(i);break;}z->flags=((hp-1)<<1)|(z->flags&1);}}
    }
    if(heal>0)FlareHealGrant(dt,heal);
    if(fx.phaseCast>0){if(!localOpen()||ControlActive()||!AirP6CombatInputAllowed()){fx.phaseCast=0;Tact256PhaseCancelCast();}
        else{fx.phaseCast=fmaxf(0,fx.phaseCast-dt);if(fx.phaseCast<=0){if(fx.phasePlaced&&localPhaseSafe(fx.phaseX,fx.phaseY)&&phaseOwned&&phaseCharges>0&&Tact256PhaseRecordTeleport()){
            soundLocal(air.x,air.y,10.f,SFX_POWER);air.x=fx.phaseX;air.y=fx.phaseY;fx.phasePlaced=0;fx.phaseX=fx.phaseY=0;if(--phaseCharges<=0){phaseOwned=0;if(phaseBeacons>0)phaseBeacons--;}
            note("PHASE SHIFT!","相位传送！");}else{Tact256PhaseCancelCast();note("BEACON OBSTRUCTED","信标落点受阻");}}}}
    if(!activeFX())memset(fx.contact,0,sizeof fx.contact);
}
