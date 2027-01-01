/* Run against the merged Preview 6 native build, not the isolated combat base. */
/* Preview 6: gameplay chain test, with a disposable data directory.
 * Uses production start, gate sync, Update, input bindings and wallet.
 * Test-only placement replaces a long seed walk. Does not claim visual QA. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "shop.h"
#include "bench.h"
#include "protocol.h"
#include "phase.h"
#include "relics.h"
#include "control_effect.h"
#include "tactical_256.h"
#include "combat_p6_wire.h"
#include "tactical_tools.h"
#include "predatory_256.h"
#include "monster_evolution.h"
#include "wallet.h"
#include "system_256.h"
#include "vertical258.h"
#include "config_256.h"
#include "loop_private.h"
#include "save.h"
#include "entity.h"
#include "warden.h"
/* External actual native spawn/debug adapters, used only to stage valid maze anchors. */
void CollectorDebugPlace(float,float,int,float);
void SpiderDebugPlace(float,float);
#define REQ(expr) do{if(!(expr)){fprintf(stderr,"air6:%d failed: %s; floor=%d phase=%d xy=%.2f,%.2f uv=%.2f,%.2f\n",__LINE__,#expr,currentLevel,air.phase,posX,posY,air.x,air.y);return 1;}checks++;}while(0)
static int checks;
static void advance(int n,int held){keys[g_bindings[ACT_INTERACT]]=held;while(n-->0)Update(.02f);}
/* New P6 enters at the actual plane, not merely proximity to a shutter. */
static void enterSwept(void){
    keys[g_bindings[ACT_MOVE_FWD]]=1;
    for(int n=0;n<35&&air.phase==AIR_OUT;n++)advance(1,0);
    keys[g_bindings[ACT_MOVE_FWD]]=0;
}
static int paid(int id){
    if(BenchHas(id))return 1;
    int p=BenchPrereqId(id);if(p>=0&&!paid(p))return 0;
    int before=WalletRun();return BenchTryBuy(id)==1&&WalletRun()==before-BenchNodeCost(id);
}
int main(void){
    (void)capture;(void)aim;
    if(!getenv("CANITY_DATA_DIR"))return 2;
    rng_world_seed(99237);RunRngSeed(99237);LoopQueueStart(START_NORMAL,0);StartGame();
    REQ(currentState==STATE_PLAYING&&!LoopRunReplacementPending()&&AirP6External());
    AirDoor d;REQ(AirGetDoor(0,&d));breakerOpen=1;for(int i=0;i<70;i++)AirSyncGate(.02f);
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);WardenReset();
    posX=d.x-.24f;posY=d.y+.13f;dirX=1;dirY=0;ApplyFov();
    /* Real maze control eligibility before entering chamber. */
    WardenSnapshot ws={.active=1,.state=4,.x=d.x-.54f,.y=d.y+.13f,.tx=posX,.ty=posY};REQ(WardenRestore(&ws));
    EvoActor *a=&evolution.actors[EVO_WARDEN];a->phase=2;Pred256ControlRecord(EVO_WARDEN,PRED_CC_JAM,2);
    REQ(TacticalInterruptWarden(posX,posY,3)<0&&a->phase==2&&a->resist==0);
    Pred256Tick(4);REQ(TacticalInterruptWarden(posX,posY,3)>0&&a->phase==0&&a->resist==18);
    WardenReset();enterSwept();REQ(air.phase==AIR_ENTRY);
    AirStationWireP6 original;REQ(AirP6Capture(&original)&&AirP6Validate(&original));
    original.u=2.5f;original.v=2.5f;
    /* Arrange a valid admitted actor snapshot on the same chamber floor, then
       let the real admitted contact loop own the hit, not a mock multiplier. */
    WalletAddRun(10000);double vals[3];
    for(int k=0;k<3;k++){
        if(k==1){REQ(paid(BENCH_THICK_SKIN));}
        if(k==2){REQ(paid(BENCH_IRON_MIND));}
        AirStationWireP6 f=original;f.special[0]=(AirP6ActorWire){1,3.04f,2.5f,0,0,2.0f};
        REQ(AirP6Validate(&f)&&AirP6Restore(&f)&&AirFollowerAt(5,NULL,NULL));
        AirFollowWire empty={.floor=currentLevel,.seed=roomSeedUsed};AirFollowLoad(&empty);
        sanity=90;AirTick(.02f);vals[k]=90-sanity;
        printf("ADMITTED WARDEN paid %d: %.4f\n",k,vals[k]);
    }
    REQ(vals[0]>0&&fabs(vals[1]/vals[0]-.8)<.001&&fabs(vals[2]/vals[0]-.56)<.001);
    printf("P6 portal Warden control and contact checks %d\n",checks);
    return 0;
}
