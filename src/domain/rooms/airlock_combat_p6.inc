/* Cabin-local flights share actual atlas launch parameters and cross only the
 * open east doorway. Local coordinates never address worldMap. */
#include "station_combat_p6.h"
#include "throwing_runtime.h"
#include "airlock_effects_p6.h"
#include "phase.h"
static AirP6FlightRecord flight6[AIR_P6_FLIGHT_COUNT];
static unsigned imported6;
static int flightFloor6,flightSeed6;
static int throwHeld6,chargeItem6=-1;

int AirP6PortalToLocal(AirDoor d,float x,float y,float *u,float *v){
    if(d.ny || (d.nx!=1&&d.nx!=-1)||!isfinite(d.x)||!isfinite(d.y)||!isfinite(x)||!isfinite(y))return 0;
    if(u)*u=(d.nx>0?1.f:6.f)+x-d.x;
    if(v)*v=2.5f+y-d.y;
    return 1;
}
int AirP6PortalToMaze(AirDoor d,float u,float v,float *x,float *y){
    if(d.ny || (d.nx!=1&&d.nx!=-1)||!isfinite(d.x)||!isfinite(d.y)||!isfinite(u)||!isfinite(v))return 0;
    if(x)*x=d.x+u-(d.nx>0?1.f:6.f);
    if(y)*y=d.y+v-2.5f;
    return 1;
}
int AirP6LocalPosition(float x,float y){return extLayout&&AirP6EffectPointValid(x,y);}
static int localThroat6(float x,float y){return extLayout&&AirEntryOpening()>0&&isfinite(x)&&isfinite(y)&&x>=1.f&&x<1.19f&&fabsf(y-2.5f)<=.26f;}
int AirP6LocalClear(float x,float y,float tx,float ty){return (AirP6LocalPosition(x,y)||localThroat6(x,y))&&(AirP6LocalPosition(tx,ty)||localThroat6(tx,ty))&&cabinClear(x,y,tx,ty);}
int AirP6LocalActor(int id,float *x,float *y){return extLayout&&AirFollowerAt(id,x,y);}
void AirP6InterruptLocal(int id,float stun){
    if(!isfinite(stun)||stun<=0||!AirP6LocalActor(id,NULL,NULL))return;
    if(id<AIR_THREAT_SLOTS)interruptFollower(id,stun);
    else {AirP6ActorWire *a=&specials6[id-AIR_THREAT_SLOTS];a->stun=fmaxf(a->stun,stun);a->hit=fmaxf(a->hit,.35f);}
}
void AirP6PushLocal(int id,float dx,float dy){
    if(!isfinite(dx)||!isfinite(dy)||!AirP6LocalActor(id,NULL,NULL))return;
    if(id<AIR_THREAT_SLOTS)moveFollower(&followers.actors[id],dx,dy);
    else{AirP6ActorWire *a=&specials6[id-AIR_THREAT_SLOTS];AirFollower v={1,a->x,a->y,a->hit};moveFollower(&v,dx,dy);a->x=v.x;a->y=v.y;}
}
int AirP6CombatInputAllowed(void){
    return extLayout&&!AirLocker7()&&(air.phase==AIR_ENTRY||air.phase==AIR_SEAL)&&PlatFocused()&&!ControlActive()&&
        !TacticalPanelOpen()&&!Tact256WheelOpen()&&!lockActive&&!calibActive&&
        !(isMapOpen&&mapFullScreen)&&!AirP6ChargeFocused();
}
static void fenceStationCombat6(void){isCharging=0;mouseCharge=0;chargeItem6=-1;throwHeld6=ActionIsDown(ACT_THROW);}
static void resetStationCombat6(void){memset(flight6,0,sizeof flight6);imported6=0;flightFloor6=flightSeed6=0;AirP6EffectsReset();fenceStationCombat6();}
static int flightPhase6(void){return extLayout&&(air.phase==AIR_OUT||air.phase==AIR_ENTRY||air.phase==AIR_SEAL)&&AirGetDoor(0,NULL);}
static void flightOwner6(void){
    if(flightFloor6!=currentLevel||flightSeed6!=roomSeedUsed){memset(flight6,0,sizeof flight6);imported6=0;flightFloor6=currentLevel;flightSeed6=roomSeedUsed;}
}
int AirP6FlightCapture(AirP6FlightWire *o){
    if(!o||!flightPhase6()||flightFloor6!=currentLevel||flightSeed6!=roomSeedUsed)return 0;
    int n=0;memset(o,0,sizeof *o);o->version=AIR_P6_FLIGHT_WIRE_VERSION;o->floor=(unsigned)currentLevel;o->roomSeed=roomSeedUsed;o->region=AIR_P6_EAST;
    for(int i=0;i<AIR_P6_FLIGHT_COUNT;i++)if(flight6[i].active){o->flight[i]=flight6[i];n++;}
    return n>0;
}
int AirP6FlightRestore(const AirP6FlightWire *i){
    if(!i){memset(flight6,0,sizeof flight6);imported6=0;return 1;}
    if(!flightPhase6()||!AirP6FlightValidate(i)||i->floor!=(unsigned)currentLevel||i->roomSeed!=roomSeedUsed)return 0;
    memcpy(flight6,i->flight,sizeof flight6);imported6=0;flightFloor6=currentLevel;flightSeed6=roomSeedUsed;return 1;
}
/* A successful geometry transaction invalidates local positions even if a
   deterministic seed is reused. A rejected proposal must preserve raw state
   before exact old roomSeed and sockets are reinstated. */
void AirP6FlightCollapseJournal(int restore){
    static struct {AirP6FlightRecord record[AIR_P6_FLIGHT_COUNT];int floor,seed;unsigned imported;} j;
    if(!restore){memcpy(j.record,flight6,sizeof flight6);j.floor=flightFloor6;j.seed=flightSeed6;j.imported=imported6;}
    else{memcpy(flight6,j.record,sizeof flight6);flightFloor6=j.floor;flightSeed6=j.seed;imported6=j.imported;}
}
void AirP6FlightCollapseAccepted(void){memset(flight6,0,sizeof flight6);imported6=0;flightFloor6=currentLevel;flightSeed6=roomSeedUsed;}
int AirP6ProjectileAt(int slot,float *x,float *y,float *z,int *item,int *active){
    int on=flightPhase6()&&flightFloor6==currentLevel&&flightSeed6==roomSeedUsed&&(unsigned)slot<AIR_P6_FLIGHT_COUNT&&flight6[slot].active;
    if(active)*active=on;
    if(!on)return 0;
    AirP6FlightRecord *s=&flight6[slot];if(x)*x=s->x;if(y)*y=s->y;if(z)*z=s->z;if(item)*item=(int)s->item;return 1;
}
int AirP6StoneAt(int slot,float *x,float *y,float *z){int item=-1;return AirP6ProjectileAt(slot,x,y,z,&item,NULL)&&item==1;}
static int freeFlight6(void){flightOwner6();for(int i=0;i<AIR_P6_FLIGHT_COUNT;i++)if(!flight6[i].active)return i;return -1;}
static int projectileKind6(int item){static const int kinds[]={0,1,4,8,10,SHOT_KIND_DECOY,12};return item<7?kinds[item]:TOOL_SHOT_FIRST+item-TOOL_FIRST_ITEM;}
static float scaleZ6(int kind){return kind==0?1.f:.44f;}
static int clearFlight6(float x,float y,float tx,float ty){return AirP6FlightPointValid(tx,ty)&&cabinClear(x,y,tx,ty);}
static float gateLift6(void){return AirEntryOpening()*1.24f;}
static int crossing6(float u,float v,float z,float nu,float nv,float nz){
    if((u-1)*(nu-1)>0||fabsf(nu-u)<.000001f)return 0;
    float t=(1.f-u)/(nu-u),side=v+(nv-v)*t,h=z+(nz-z)*t;
    return t>=0&&t<=1&&fabsf(side-2.5f)<=.38f&&h>=0&&h<=gateLift6()&&gateLift6()>0;
}
/* Phase keeps its last legal atlas landing while the moving beacon's center
   is inside the actual open jamb band. No other walls get this exception. */
int AirP6ProjectileTransit(float x,float y,float z,float nx,float ny,float nz,float radius){
    if(!flightPhase6() || gateLift6()<=0 || !isfinite(x)||!isfinite(y)||!isfinite(z)||!isfinite(nx)||!isfinite(ny)||!isfinite(nz))return 0;
    AirDoor d;float u,v,nu,nv;if(!AirGetDoor(0,&d)||!AirP6PortalToLocal(d,x,y,&u,&v)||!AirP6PortalToLocal(d,nx,ny,&nu,&nv))return 0;
    float side=fminf(.38f,.5f-fmaxf(0,radius));
    return u>=.52f&&u<=1.f&&nu>=.62f&&nu<=1.f&&fabsf(v-2.5f)<=side&&fabsf(nv-2.5f)<=side&&z>=0&&nz>=0&&z<=gateLift6()&&nz<=gateLift6()&&!ShotBlocked(nx,ny);
}
int AirP6PhaseTransit(float x,float y,float z,float nx,float ny,float nz){return AirP6ProjectileTransit(x,y,z,nx,ny,nz,.24f);}
static int importFlight6(int item,float x,float y,float z,float nx,float ny,float nz,float vx,float vy,float vz,float life,float age,float charge,unsigned hit){
    if(!flightPhase6()||!isfinite(life)||life<=0||vx<=0||x<0||y<0||x>=MAP_WIDTH||y>=MAP_HEIGHT||VHDeck((int)x,(int)y))return 0;
    AirDoor d;float u,v,nu,nv;if(!AirGetDoor(0,&d)||!AirP6PortalToLocal(d,x,y,&u,&v)||!AirP6PortalToLocal(d,nx,ny,&nu,&nv))return 0;
    if(u>=1.f||nu<1.f||nz<0.f||nz>1.45f||!crossing6(u,v,z,nu,nv,nz)||!clearFlight6(1.f,2.5f,nu,nv))return 0;
    int i=freeFlight6();if(i<0)return 0;
    flight6[i]=(AirP6FlightRecord){.active=1,.item=(unsigned)item,.hitMask=hit,.x=nu,.y=nv,.z=nz,.vx=vx,.vy=vy,.vz=vz,.life=fminf(life,2.f),.age=fminf(age,2.f),.charge=charge};
    imported6|=1u<<i;return 1;
}
int AirP6ImportShot(int i,float nx,float ny,float nz){
    if((unsigned)i>=MAX_SHOTS||!shot[i].active)return 0;
    Shot *s=&shot[i];int item=ThrowFlightItem(s->kind);if(item<=0||item==10||item==12)return 0;
    float z=scaleZ6(s->kind),vz=ThrowFlightVerticalScale(s->kind);
    if(!importFlight6(item,s->x,s->y,s->z*z,nx,ny,nz*z,s->vx,s->vy,(s->vz-ThrowFlightGravity(s->kind)*(nx-s->x)/fmaxf(.001f,s->vx))*vz,s->life,s->age,s->charge,s->hitMask))return 0;
    s->active=0;return 1;
}
int AirP6ImportFlare(int i,float nx,float ny,float nz){
    if((unsigned)i>=MAX_THROWN||!thrown[i].active||thrown[i].type!=0)return 0;
    AirDoor d;float u,v,nu,nv;if(!AirGetDoor(0,&d)||!AirP6PortalToLocal(d,thrown[i].x,thrown[i].y,&u,&v)||!AirP6PortalToLocal(d,nx,ny,&nu,&nv)||u>=1.f||nu<1.f)return 0;
    float t=(1.f-u)/(nu-u);if(fabsf(v+(nv-v)*t-2.5f)>.22f)return 0;
    Thrown *s=&thrown[i];if(!importFlight6(0,s->x,s->y,s->z,nx,ny,nz,s->vx,s->vy,s->vz-GRAVITY*(nx-s->x)/fmaxf(.001f,s->vx),2,0,.5f,0))return 0;
    s->active=0;return 1;
}
static int exportFlight6(AirP6FlightRecord *s,float x,float y,float z){
    if(!crossing6(s->x,s->y,s->z,x,y,z))return 0;
    AirDoor d;float wx,wy;if(!AirGetDoor(0,&d)||!AirP6PortalToMaze(d,x,y,&wx,&wy)||ShotBlocked(wx,wy))return 0;
    if(s->item==0){for(int i=0;i<MAX_THROWN;i++)if(!thrown[i].active){thrown[i]=(Thrown){.active=1,.x=wx,.y=wy,.z=z,.vx=s->vx,.vy=s->vy,.vz=s->vz,.life=FLARE_LIFE_SECONDS,.type=0};memset(s,0,sizeof *s);return 1;}return 0;}
    int kind=projectileKind6((int)s->item);
    for(int i=0;i<MAX_SHOTS;i++)if(!shot[i].active){shot[i]=(Shot){.active=1,.kind=kind,.x=wx,.y=wy,.z=z/scaleZ6(kind),.vx=s->vx,.vy=s->vy,.vz=s->vz/ThrowFlightVerticalScale(kind),.life=s->life,.age=s->age,.charge=s->charge,.hitMask=s->hitMask,.ignoreTarget=-1};if(kind==12)PhaseFlightBegin(i,d.x-.32f,wy);memset(s,0,sizeof *s);return 1;}
    return 0;
}
static int localContact6(AirP6FlightRecord *s,int landed){
    int hit=0;for(int i=0;i<AirP6ThreatSlots();i++){
        float x,y;unsigned bit=1u<<i;float r=landed?1.5f:.59f;
        if((s->hitMask&bit)||!AirP6LocalActor(i,&x,&y)||!cabinClear(s->x,s->y,x,y)||Dist2(x,y,s->x,s->y)>r*r)continue;
        s->hitMask|=bit;hit=1;
        if(s->item==1)AirP6InterruptLocal(i,landed?.35f:.5f);
    }
    return hit;
}
static void landFlight6(AirP6FlightRecord *s){
    /* The flight center can touch a wall/counter closer than a settled prop
       or phase destination. Retreat only to the nearest legal interior
       footprint, on this already-traversed side of the solid surface. */
    float x=s->x,y=s->y;
    if(!AirP6LocalPosition(x,y)){
        float tx=fminf(5.76f,fmaxf(1.19f,x)),ty=cabinY(tx,y);
        if(AirP6LocalPosition(tx,ty)&&cabinClear(x,y,tx,ty)){x=tx;y=ty;}
    }
    if(AirP6LocalPosition(x,y))AirP6EffectImpact((int)s->item,x,y,s->charge,s->hitMask);
    memset(s,0,sizeof *s);
}
static int launchLocal6(int item,float charge){
    if(item==6&&RejectHeartBeacon())return 0;
    if(InventoryCount(item)<=0||!AirP6EffectCanUse(item))return 0;
    int direct=AirP6EffectDirect(item,charge);
    if(direct>=0){if(!direct)return 0;if(item!=6&&!InventoryConsume(item))return 0;totalThrown++;return 1;}
    if(item==5&&charge<.1f){if(!AirP6LocalPosition(air.x,air.y)||!InventoryConsume(item))return 0;AirP6EffectImpact(item,air.x,air.y,.1f,0);totalThrown++;return 1;}
    if(charge<.1f&&item<TOOL_FIRST_ITEM)return 0;
    if(item==7){int count=0;for(int k=0;k<MAX_SHOTS;k++){count+=shot[k].active&&shot[k].kind==TOOL_SHOT_FIRST;count+=flight6[k].active&&flight6[k].item==7;}for(int k=0;k<2;k++)count+=tactical.acoustic[k].ttl>0;for(int k=0;k<AIR_P6_EFFECT_LIMIT;k++){int id=-1;if(AirP6EffectAt(k,&id,NULL,NULL,NULL,NULL)&&id==7)count++;}if(count>=2)return 0;}
    if(item==6){if(Tact256PhaseCasting())return 0;for(int k=0;k<MAX_SHOTS;k++)if((shot[k].active&&shot[k].kind==12)||(flight6[k].active&&flight6[k].item==6))return 0;}
    int i=freeFlight6();Shot q;
    if(i<0||!ThrowBuildFlight(item,charge,air.x,air.y,dirX,dirY,&q))return 0;
    if(item!=6&&!InventoryConsume(item))return 0;
    if(item==6)PhaseResetPlacement();
    flight6[i]=(AirP6FlightRecord){.active=1,.item=(unsigned)item,.x=q.x,.y=q.y,.z=q.z*scaleZ6(q.kind),.vx=q.vx,.vy=q.vy,.vz=q.vz*ThrowFlightVerticalScale(q.kind),.life=q.life,.charge=q.charge};
    totalThrown++;PlaySfx(SFX_THROW,.52f);return 1;
}
/* World integration runs first; newly imported flights continue next tick.
   Exported flights continue in canonical world integration on next tick. */
void AirP6MazeFlightTick(float dt){
    if(!flightPhase6()){if(extLayout){memset(flight6,0,sizeof flight6);imported6=0;}return;}
    flightOwner6();AirP6EffectTick(dt);
    for(int i=0;i<AIR_P6_FLIGHT_COUNT;i++){
        AirP6FlightRecord *s=&flight6[i];if(!s->active||(imported6&(1u<<i)))continue;
        int kind=projectileKind6((int)s->item);float gravity=ThrowFlightGravity(kind)*ThrowFlightVerticalScale(kind);
        s->life-=dt;s->age+=dt;int steps=1+(int)(hypotf(s->vx,s->vy)*dt/.1f);float h=dt/steps;
        for(int k=0;k<steps&&s->active;k++){
            float x=s->x+s->vx*h,y=s->y+s->vy*h,z=s->z+(s->vz-.5f*gravity*h)*h;s->vz-=gravity*h;
            if(x<1.f&&s->life>0&&exportFlight6(s,x,y,z))break;
            if(z<=0||z>1.45f||s->life<=0||!clearFlight6(s->x,s->y,x,y)){landFlight6(s);break;}
            s->x=x;s->y=y;s->z=z;int hit=z<.84f&&localContact6(s,0);
            if(hit&&s->item!=1){landFlight6(s);break;}
        }
    }
    imported6=0;
}
static void tickStationCombat6(float dt){
    int allowed=AirP6CombatInputAllowed(),heldNow=ActionIsDown(ACT_THROW);
    if(allowed && IsActionPressed(ACT_DECOY) && AirP6EffectAbilityEdge())keyPressed[g_bindings[ACT_DECOY]]=0;
    if(allowed && IsActionPressed(ACT_PHASE_TELE)){AirP6EffectPhaseEdge();keyPressed[g_bindings[ACT_PHASE_TELE]]=0;}
    if(!allowed && air.phase==AIR_ENTRY && PlatFocused() && heldNow&&!throwHeld6 && ControlCurrent()==CTRL_SPIDER_WEB && !TacticalPanelOpen()&&!Tact256WheelOpen()&&!lockActive&&!calibActive){
        int bound=throwSelected==TOOL_FIRST_ITEM+TOOL_SOLVENT||SkillOwned(SK_NIGHTWALKER);for(int i=0;i<4;i++)bound|=tactical.quick[i]==TOOL_FIRST_ITEM+TOOL_SOLVENT;
        if(bound&&launchLocal6(TOOL_FIRST_ITEM+TOOL_SOLVENT,.1f))throwCd=StationSwitch7(.45f);
    }
    ProtocolStationTick(dt,allowed);
    throwCd=fmaxf(0,throwCd-dt);
    if(!allowed||ActionIsDown(ACT_CANCEL_CHARGE)||(chargeItem6>=0&&chargeItem6!=throwSelected)){
        isCharging=0;mouseCharge=0;chargeItem6=-1;
    }else{
        if(heldNow&&!throwHeld6&&throwCd<=0&&InventoryCount(throwSelected)>0){isCharging=1;mouseCharge=0;chargeItem6=throwSelected;}
        if(isCharging&&heldNow)mouseCharge=fminf(1,mouseCharge+dt/TUNE_CHARGE_FULL_SECONDS);
        if(isCharging&&!heldNow){if(launchLocal6(chargeItem6,mouseCharge))throwCd=StationSwitch7(.45f);isCharging=0;mouseCharge=0;chargeItem6=-1;}
    }
    throwHeld6=heldNow;
    if(flightPhase6())UpdateShots(dt);
}
