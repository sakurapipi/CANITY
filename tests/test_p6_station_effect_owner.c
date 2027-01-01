/* Real same-floor fracture transaction, with only the validator fault injected
   for the rollback case. Controlled setup lands local effects and walks out
   through the actual open threshold before invoking the normal collapse path. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "airlock_effects_p6.h"
#include "station_combat_p6.h"
#include "phase.h"
#include "tactical_256.h"
#include "collapse.h"
#include "map_validator.h"
#include "warden.h"
#include "spider.h"
#include "entity.h"
#include "neutral.h"
static int checks,errors,fault;
#define CK(v) do{checks++;if(!(v)){errors++;fprintf(stderr,"owner L%d %s; seed=%d phase=%d collapse=%d\n",__LINE__,#v,roomSeedUsed,air.phase,collapsedLevel);}}while(0)
void __real_MapValidate(MapCheck *m);
void __wrap_MapValidate(MapCheck *m){__real_MapValidate(m);if(fault)m->ok=0;}
static void clearActors(void){memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);WardenReset();SpiderReset();ScavengerReset();CollectorReset();NeutralReset();}
int main(int argc,char **argv){
    (void)capture;(void)aim;
    if(argc!=2||!getenv("CANITY_DATA_DIR"))return 2;
    const int reject=atoi(argv[1]);
    Config256SetSeedOverride(1,314200);rng_world_seed(314200);RunRngSeed(314200);LoopQueueStart(START_NORMAL,0);StartGame();
    AirDoor door;CK(AirP6External()&&AirGetDoor(0,&door));
    breakerOpen=1;for(int i=0;i<70;i++)AirSyncGate(.02f);clearActors();
    posX=door.x-.24f;posY=door.y;dirX=1;dirY=0;ApplyFov();keys[g_bindings[ACT_MOVE_FWD]]=1;for(int i=0;i<80&&air.phase==AIR_OUT;i++)Update(.02f);keys[g_bindings[ACT_MOVE_FWD]]=0;CK(air.phase==AIR_ENTRY);if(air.phase!=AIR_ENTRY)return 2;
    phaseBeacons=1;PhaseReset();AirP6EffectImpact(6,4.f,2.5f,.5f,0);AirP6EffectImpact(7,3.5f,2.5f,.5f,0);CK(AirP6PhaseAt(NULL,NULL));
    air.x=1.35f;air.y=2.5f;dirX=-1;dirY=0;ApplyFov();keys[g_bindings[ACT_MOVE_FWD]]=1;for(int i=0;i<80&&air.phase==AIR_ENTRY;i++)Update(.02f);keys[g_bindings[ACT_MOVE_FWD]]=0;CK(air.phase==AIR_OUT);if(air.phase!=AIR_OUT)return 2;
    AirP6EffectWire before,after;CK(AirP6EffectCapture(&before)&&before.phasePlaced);
    int oldSeed=roomSeedUsed;Config256SetSeedOverride(1,314401);fault=reject;CollapseBegin();CollapseTick(.85f);fault=0;
    int active=AirP6EffectCapture(&after);printf("collapse %s old/new seed %d/%d, accepted=%d effect=%d phase=%u\n",reject?"faulted":"normal",oldSeed,roomSeedUsed,collapsedLevel,active,after.phasePlaced);
    if(reject){CK(!collapsedLevel&&roomSeedUsed==oldSeed);CK(active&&memcmp(&before,&after,sizeof before)==0);}
    else {CK(collapsedLevel&&roomSeedUsed!=oldSeed);CK(!active&&!AirP6PhaseAt(NULL,NULL));}
    printf("regional effect collapse %d checks %d failures\n",checks,errors);return !!errors;
}
