/* Controlled real admitted targets with production effect consumers.
   Station input/flight paths are exercised separately by station lane. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "station_combat_p6.h"
#include "airlock_effects_p6.h"
#include "phase.h"
#include "protocol.h"
#include "control_effect.h"
#include "tactical_256.h"
#include "tactical_tools.h"
#include "predatory_256.h"
#include "monster_evolution.h"
#include "entity.h"
#include "warden.h"
#include "spider.h"
#include "wallet.h"
#include "skills.h"
#include "sound_event.h"
#include "throwing.h"
#include "save.h"
#include "loop_private.h"
#include "item_effects.h"
#include "progression.h"
#include "bench.h"
void CollectorDebugPlace(float,float,int,float);
void ScavengerForcePlace(float,float);
static int checks,errors;
#define CK(v) do{checks++;if(!(v)){errors++;fprintf(stderr,"station effect L%d %s; phase=%d xy=%.2f %.2f role=%d\n",__LINE__,#v,air.phase,air.x,air.y,protocolRun.role);}}while(0)
static AirStationWireP6 entry;
static AirDoor door;
static int findZone(int item,float*r,float*t){for(int i=0;i<AIR_P6_EFFECT_LIMIT;i++){int k;if(AirP6EffectAt(i,&k,NULL,NULL,r,t)&&k==item)return i;}return -1;}
static void reset(void){
    AirP6EffectsReset();ProtocolFloorReset();protocolRun.nodes=0;protocolRun.role=0;protocolRun.cooldown=0;
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);WardenReset();SpiderReset();ScavengerReset();CollectorReset();EvolutionResetFloor();ControlReset();
    air.phase=AIR_ENTRY;air.time=0;AirP6Restore(&entry);AirFollowWire f={.floor=currentLevel,.seed=roomSeedUsed};AirFollowLoad(&f);
    air.x=2.4f;air.y=2.5f;dirX=1;dirY=0;ApplyFov();battery=100;sanity=80;stamina=100;
}
static void ordinary(int slot,float x,float y){AirFollowWire f={.floor=currentLevel,.seed=roomSeedUsed};AirFollowSave(&f);f.actors[slot]=(AirFollower){1,x,y,0};f.speed[slot]=2;
    Monster*m=slot<3?&monHunters[slot]:&lightBeasts[slot-3];*m=(Monster){.active=1,.x=door.x-.5f,.y=door.y,.speed=2,.state=1};AirFollowLoad(&f);}
static void special(int slot,float x,float y){AirStationWireP6 f;AirP6Capture(&f);f.special[slot]=(AirP6ActorWire){1,x,y,0,0,2};AirP6Restore(&f);}
static void roleNodes(int role,int a,int b,int c,int d){protocolRun.role=role;protocolProfile.unlocked|=1u<<role;protocolProfile.selected=(unsigned)role;hiddenIn=0;int oldTraining=trainingMode;trainingMode=1;WalletAddRun(10000);int ids[]={a,b,c,d};for(int i=0;i<4;i++)if(ids[i]>=0)CK(ProtocolBuyNode(ids[i])==1);trainingMode=oldTraining;hiddenIn=-1;}
int main(void){(void)capture;(void)aim;if(!getenv("CANITY_DATA_DIR"))return 2;
    rng_world_seed(99237);RunRngSeed(99237);LoopQueueStart(START_NORMAL,0);StartGame();CK(currentState==STATE_PLAYING&&AirP6External());
    CK(AirGetDoor(0,&door));breakerOpen=1;for(int i=0;i<70;i++)AirSyncGate(.02f);
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);WardenReset();SpiderReset();ScavengerReset();CollectorReset();
    posX=door.x-.24f;posY=door.y;dirX=1;dirY=0;ApplyFov();keys[g_bindings[ACT_MOVE_FWD]]=1;for(int i=0;i<80&&air.phase==AIR_OUT;i++)Update(.02f);keys[g_bindings[ACT_MOVE_FWD]]=0;CK(air.phase==AIR_ENTRY);if(air.phase!=AIR_ENTRY)return 2;CK(AirP6Capture(&entry));entry.u=2.4f;entry.v=2.5f;
    reset();roleNodes(1,0,1,-1,-1);ordinary(0,4.1f,2.5f);ordinary(1,5.0f,2.5f);ProtocolActivate();float x,y,r,t;
    CK(battery==88&&fabsf(protocolRun.cooldown-38)<.001f&&AirP6RoleAt(NULL,&x,&y,NULL,NULL,&t));
    AirP6EffectTick(.02f);CK(AirP6EffectSpeed(0,4.1f,2.5f)<.99f&&AirP6EffectSpeed(1,5.f,2.5f)==1.f);
    CK(ProtocolAbilityMarker(&x,&y)==0);printf("Mason actual cost %g local slowdown %g far %g\n",100-battery,AirP6EffectSpeed(0,4.1f,2.5f),AirP6EffectSpeed(1,5.f,2.5f));
    reset();roleNodes(2,0,1,3,5);ordinary(3,5.0f,2.5f);float before=sanity;ProtocolActivate();CK(before-sanity==4&&AirP6RoleAt(NULL,&x,&y,NULL,NULL,&t));
    float tx=0,ty=0;CK(AirP6EffectTarget(3,5.f,2.5f,&tx,&ty)&&fabsf(tx-x)<.01f);CK(!ProtocolOpticalTarget(&tx,&ty));float old=x;AirP6EffectTick(.1f);CK(AirP6RoleAt(NULL,&x,&y,NULL,NULL,&t)&&x>old);printf("Lumen actual cost %g local marker %.3f->%.3f\n",before-sanity,old,x);
    reset();FlareHealReset();sanity=60;AirP6EffectImpact(0,3.2f,2.5f,.5f,0);before=FlareHealBudgetLeft();AirP6EffectTick(.5f);CK(sanity>60&&fabsf((before-FlareHealBudgetLeft())-(sanity-60))<.001f&&findZone(0,&r,&t)>=0&&t<25);
    reset();SoundEventResetStats();AirP6EffectImpact(1,3.0f,2.5f,.5f,0);int sounds=SoundEventTotalEmitted();printf("Open east portal local stone world sound events=%d\n",sounds);CK(sounds>0);
    /* Actual seal lever edge shuts the throat; a late stone cannot leak through. */
    reset();air.x=1.36f;air.y=2.62f;dirX=0;dirY=1;keys[g_bindings[ACT_INTERACT]]=0;AirTick(.02f);keys[g_bindings[ACT_INTERACT]]=1;AirTick(.02f);keys[g_bindings[ACT_INTERACT]]=0;CK(air.phase==AIR_SEAL);for(int n=0;n<50&&air.phase==AIR_SEAL;n++)AirTick(.02f);CK(air.phase==AIR_PRESSURE&&AirEntryOpening()==0);SoundEventResetStats();AirP6EffectImpact(1,3.f,2.5f,.5f,0);CK(SoundEventTotalEmitted()==0);
    reset();AirP6EffectImpact(2,3.5f,2.5f,.5f,0);AirP6EffectTick(.7f);CK(AirP6EffectSmoke(2.4f,2.5f,4.5f,2.5f)>.8f);CK(!smokes[0].active);
    reset();ordinary(0,3.6f,2.5f);ordinary(3,3.7f,2.5f);AirP6EffectImpact(3,3.5f,2.5f,.5f,1u);CK(fabsf(AirP6EffectSpeed(-1,2.4f,2.5f)-.85f)<.001f&&fabsf(AirP6EffectSpeed(0,3.6f,2.5f)-.6f)<.001f&&fabsf(AirP6EffectSpeed(3,3.7f,2.5f)-.55f)<.001f&&AirFollowerStunned(0));
    reset();ordinary(0,5.f,2.5f);AirP6EffectImpact(4,3.5f,2.5f,.5f,0);CK(AirP6EchoActor(0)&&!AirP6EchoActor(1));int i=findZone(4,&r,&t);CK(i>=0&&fabsf(r-7.f/3)<.01f);AirP6EffectTick(.82f);CK(findZone(4,&r,&t)==i&&fabsf(r-14.f/3)<.01f);AirP6EffectTick(.82f);CK(findZone(4,&r,&t)==i&&fabsf(r-7.f)<.01f);
    reset();AirP6EffectImpact(5,4.0f,2.5f,.5f,0);CK(findZone(5,&r,&t)>=0&&r==0);CK(AirP6EffectAbilityEdge()&&findZone(5,&r,&t)>=0&&r>1);ordinary(0,3.f,2.5f);CK(AirP6EffectTarget(0,3.f,2.5f,&tx,&ty)&&fabsf(tx-4.f)<.001f);
    reset();phaseBeacons=1;PhaseReset();AirP6EffectImpact(6,4.f,2.5f,.5f,0);CK(AirP6PhaseAt(&x,&y)&&phaseOwned&&phaseCharges==2&&!phasePlaced);ordinary(0,4.f,2.5f);CK(AirP6EffectPhaseEdge()&&!Tact256PhaseCasting()&&phaseCharges==2);AirFollowWire f={.floor=currentLevel,.seed=roomSeedUsed};AirFollowLoad(&f);CK(AirP6EffectPhaseEdge()&&Tact256PhaseCasting());AirP6EffectTick(.81f);CK(!AirP6PhaseAt(&x,&y)&&phaseCharges==1&&Tact256PhaseCooldownLeft()==15&&fabsf(air.x-4.f)<.01f);
    reset();AirP6EffectImpact(7,3.5f,2.5f,.5f,0);AirP6EffectImpact(7,4.5f,2.5f,.5f,0);CK(!AirP6EffectCanUse(7)&&fabsf(AirP6EffectNoise(3.5f,2.5f,0)-.25f)<.001f&&fabsf(AirP6EffectNoise(3.5f,2.5f,1)-.10f)<.001f);
    reset();ordinary(3,3.6f,2.5f);AirP6EffectImpact(8,3.5f,2.5f,.5f,0);CK(AirFollowerStunned(3)&&evolution.actors[3].signal>0&&evolution.actors[3].resist==10);float signal=evolution.actors[3].signal;AirP6EffectImpact(8,3.5f,2.5f,.5f,0);CK(evolution.actors[3].signal==signal);
    reset();CK(!AirP6EffectCanUse(9)&&AirP6EffectDirect(9,.5f)==0);AirP6EffectSpawnWeb(3.5f,2.5f,5);CK(AirP6EffectWebAt(3.5f,2.5f)&&AirP6EffectCanUse(9));CK(AirP6EffectDirect(9,.5f)==1&&!AirP6EffectWebAt(3.5f,2.5f));AirP6EffectSpawnWeb(3.5f,2.5f,5);CK(!AirP6EffectWebAt(3.5f,2.5f));
    reset();CK(AirP6EffectDirect(10,.5f)==0);CollectorDebugPlace(door.x-.5f,door.y,100,10);special(3,3.4f,2.5f);int money=WalletRun();CK(AirP6EffectCanUse(10)&&AirP6EffectDirect(10,.5f)==1&&WalletRun()==money&&findZone(15,&r,&t)>=0);CK(AirP6EffectDirect(10,.5f)==0&&AirP6EffectInteract()&&WalletRun()==money+50&&!AirP6EffectInteract());
    reset();money=WalletRun();AirP6EffectSpawnWeb(4.f,2.5f,5);CK(!AirP6EffectRevealAt(4.f,2.5f,14));AirP6EffectImpact(11,3.5f,2.5f,.5f,0);CK(AirP6EffectRevealAt(4.f,2.5f,14)&&!AirP6EffectRevealAt(5.7f,2.5f,14));CK(findZone(11,&r,&t)>=0&&fabsf(t-ProgressionToolValue(PG_DUST_TIME))<.001f&&WalletRun()==money);
    reset();CK(AirP6EffectDirect(12,.5f)==0);ScavengerForcePlace(door.x-.5f,door.y);special(2,3.4f,2.5f);Pred256ScavSetAlertForTest(65);CK(AirP6EffectDirect(12,.5f)==1&&fabsf(Pred256ScavAlert()-40)<.001f&&Tact256TraceSuppressRemaining()==8);
    reset();WardenSnapshot w={.active=1,.state=4,.x=door.x-.5f,.y=door.y,.tx=posX,.ty=posY};CK(WardenRestore(&w));special(0,3.5f,2.5f);EvoActor*a=&evolution.actors[EVO_WARDEN];a->phase=2;AirP6EffectImpact(13,3.5f,2.5f,.5f,0);CK(a->resist==18&&a->phase==0&&AirFollowerStunned(5));
    /* A real resumable local field, role, and phase placement checkpoint. */
    reset();Tact256RestorePhaseCooldown(0);PhaseReset();phaseBeacons=1;roleNodes(1,0,1,-1,-1);ProtocolActivate();AirP6EffectImpact(6,4.f,2.5f,.5f,0);AirP6EffectImpact(7,3.5f,2.5f,.5f,0);AirP6EffectWire wire;CK(AirP6EffectCapture(&wire)&&AirP6EffectValidate(&wire));SaveGame();CK(g_saveState==1);
    CK(AirP6EffectPhaseEdge()&&Tact256PhaseCasting());Tact256Tick(.25f);AirP6EffectTick(.25f);CK(AirP6EffectCapture(&wire)&&AirP6EffectValidate(&wire)&&fabsf(wire.phaseCast-.55f)<.001f);SaveGame();CK(g_saveState==1);
    float progress=Tact256PhaseCastProgress();AirP6EffectsReset();CK(!Tact256PhaseCasting()&&AirP6EffectRestore(&wire)&&Tact256PhaseCasting()&&fabsf(Tact256PhaseCastProgress()-progress)<.001f);
    printf("P6 actual regional effects %d checks %d failures; checkpoint=%s\n",checks,errors,getenv("CANITY_DATA_DIR"));return !!errors;
}
