/* Preview 6: gameplay chain test, with a disposable data directory.
 * Uses production start, gate sync, Update, input bindings and wallet.
 * Test-only placement replaces a long seed walk. Does not claim visual QA. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "shop.h"
#include "station7.h"
#include "wallet.h"
#include "system_256.h"
#include "vertical258.h"
#include "config_256.h"
#include "loop_private.h"
#include "save.h"
#include "entity.h"
#include "warden.h"
#include "cart260.h"
#include "predatory_256.h"
#include "monster_evolution.h"
#include "tactical_256.h"
#include "upgrade_run.h"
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
int main(void){
    if(!getenv("CANITY_DATA_DIR"))return 2;
    (void)capture;(void)aim;
    rng_world_seed(99237);RunRngSeed(99237);LoopQueueStart(START_NORMAL,0);StartGame();
    REQ(currentState==STATE_PLAYING&&!LoopRunReplacementPending());
    REQ(AirP6External() && !AirNative());
    AirDoor d;REQ(AirGetDoor(0,&d)&&d.nx==1&&d.ny==0&&!AirGetDoor(1,NULL));
    int x=(int)d.x,y=(int)d.y;REQ(!worldMap[y][x]&&!worldMap[y][x-1]&&worldMap[y][x+1]);
    REQ(AirReserved(x,y)&&AirReserved(x-1,y)&&AirP6SpawnReserved(x+.5f,y+.5f));
    int reserved=0;for(int j=0;j<MAP_HEIGHT;j++)for(int i=0;i<MAP_WIDTH;i++)reserved+=!!AirReserved(i,j);
    REQ(reserved<=3);
    AirStationWireP6 w;REQ(AirP6Capture(&w)&&AirP6Validate(&w)&&w.region==AIR_P6_MAZE);
    AirStationWireP6 bad=w;bad.u=NAN;REQ(!AirP6Validate(&bad));bad=w;bad.eastX=MAP_WIDTH;REQ(!AirP6Validate(&bad));
    for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
    for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
    WardenReset();ScavengerReset();
    /* Generate the tenth enemy through the actual four-entry trigger
       before opening the exit; only put its later pose on the sill. */
    REQ(hideSpotCount>0);hiddenIn=0;hideStreak=4;ScavengerTickTrigger(.02f);hiddenIn=-1;
    REQ(ScavengerActive());
    /* Only establish the real powered condition: the actual threshold, walking,
       seal, pressure, service and exit all still run through production code. */
    breakerOpen=1;for(int i=0;i<70;i++)AirSyncGate(.02f);
    posX=d.x-.24f;posY=d.y+.13f;dirX=1;dirY=0;ApplyFov();
    enterSwept();REQ(air.phase==AIR_ENTRY&&fabsf(air.y-2.63f)<.06f);
    REQ(AirP6Capture(&w)&&AirP6Validate(&w)&&w.region==AIR_P6_EAST);
    keys[g_bindings[ACT_MOVE_BACK]]=1;advance(18,0);keys[g_bindings[ACT_MOVE_BACK]]=0;
    REQ(air.phase==AIR_OUT&&posX<d.x&&!Blocked(posX,posY));
    posX=d.x-.21f;posY=d.y;enterSwept();REQ(air.phase==AIR_ENTRY);
    air.x=4.1f;air.y=2.5f;dirX=-1;dirY=0;ApplyFov();
    float mx=d.x-.259f,my=d.y;
    for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i]=(Monster){.active=1,.x=mx,.y=my,.speed=2,.state=1};
    for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i]=(Monster){.active=1,.x=mx,.y=my,.speed=2,.state=1};
    WardenSnapshot ward={.active=1,.state=4,.x=mx,.y=my,.tx=mx,.ty=my};
    REQ(WardenRestore(&ward));SpiderDebugPlace(mx,my);CollectorDebugPlace(mx,my,5,0);
    parasite=(Monster){.active=1,.x=mx,.y=my,.speed=2};
    ScavengerCart260(mx,my,0);Pred256SetAction(EVO_SCAV,PRED_ACT_CHASE,0);
    advance(2,0);
    REQ(AirThreatCount()==10 && AirFollowerAt(5,NULL,NULL) && AirFollowerAt(6,NULL,NULL)&&AirFollowerAt(7,NULL,NULL)&&AirFollowerAt(8,NULL,NULL)&&AirFollowerAt(9,NULL,NULL));
    REQ(AirP6WardenWitness());
    REQ(AirP6Capture(&w)&&AirP6Validate(&w));
    for(int i=0;i<AIR_P6_SPECIAL_COUNT;i++)REQ(w.special[i].entered);
    AirFollowWire ordinary;REQ(AirFollowSave(&ordinary));for(int i=0;i<AIR_THREAT_SLOTS;i++)REQ(ordinary.actors[i].entered);
    float sx=mx,sy=my,gain=1;REQ(AirP6Acoustic(&sx,&sy,&gain)==1&&gain<1.f);
    SaveGame();REQ(g_saveState==1);
    if(getenv("P6_TEST_ENTRY_ONLY")){printf("P6 isolated entry fixture: %d occupants\n",AirThreatCount());return 0;}
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    REQ(LoadSettings());ContinueRun();REQ(air.phase==AIR_ENTRY&&AirThreatCount()==10);
#ifdef SCAVENGER_SLOW_CLEAR_P6
    ScavengerSlowApply(38.f);ApplyHunterSlow(.5f,20.f);REQ(ScavengerSlowRemaining()>0);
#endif
    /* Ten overlapping pursuers are lethal if the fixture teleports into
       melee; apply the real heavy-swing contact parameters first, then
       operate the lever and move away. */
    air.x=2.15f;air.y=2.5f;dirX=-1;dirY=0;ApplyFov();
    WrenchActionSpec heavy;Tact256WrenchSpec(WRENCH_ACT_HEAVY,RunUpgWrenchLevel(),&heavy);
    REQ(AirWrenchContact(heavy.range,heavy.halfArcCos,heavy.knockback,2.5f)==10);
    air.x=1.35f;air.y=2.5f;dirX=0;dirY=1;ApplyFov();advance(2,0);advance(1,1);REQ(air.phase==AIR_SEAL);
    dirX=1;dirY=0;ApplyFov();keys[g_bindings[ACT_MOVE_FWD]]=1;advance(50,0);keys[g_bindings[ACT_MOVE_FWD]]=0;
    REQ(air.phase==AIR_PRESSURE&&currentState==STATE_PLAYING);
    sx=mx;sy=my;gain=1;REQ(AirP6Acoustic(&sx,&sy,&gain)==0);
    advance(60,0);REQ(air.phase==AIR_PRESSURE&&AirFollowerStunned(0)&&AirFollowerStunned(5));
    advance(320,0);REQ(air.phase==AIR_READY&&!flashlightOn&&!AirThreatCount());
#ifdef SCAVENGER_SLOW_CLEAR_P6
    REQ(ScavengerSlowRemaining()==0&&FxSnapshot(FX_SLOW,1).remain>0);
#endif
    /* Seal must reject the next valid enemy(s) already standing on the
       maze side. Their world identities remain active but cannot attack the
       cabin, reserve an occupant slot or pass sound through the shut leaf. */
    monHunters[0]=(Monster){.active=1,.x=mx,.y=my,.speed=3,.state=1};
    WardenSnapshot outside={.active=1,.state=4,.x=mx,.y=my,.tx=mx,.ty=my};
    REQ(WardenRestore(&outside));float sealedSanity=sanity;
    advance(100,0);
    REQ(air.phase==AIR_READY&&!AirThreatCount()&&sanity>=sealedSanity-.001f&&monHunters[0].active&&WardenActive());
    WalletAddRun(1000);battery=5;float oldB=battery;int oldG=WalletRun();
    air.x=CounterSlotX(4);air.y=2.8f;dirX=0;dirY=-1;ApplyFov();advance(2,0);REQ(CounterRow()==4);
    advance(1,1);REQ(AirP6ChargeFocused()&&WalletRun()==oldG&&battery==oldB);
    advance(1,0);float beforeU=air.x,beforeV=air.y;
    keys[g_bindings[ACT_MOVE_RIGHT]]=1;advance(5,0);REQ(fabsf(air.x-beforeU)<.001f&&fabsf(air.y-beforeV)<.001f);
    keys[g_bindings[ACT_MOVE_RIGHT]]=0;advance(1,0);advance(1,1);
    REQ(battery>oldB&&WalletRun()<oldG&&(airServices&AIR_CHARGED));
    advance(2,0);REQ(!AirP6ChargeFocused());
    sanity=SanityMax();REQ(!AirP6Rest());sanity-=14;float pre=sanity;
    REQ(AirP6Rest()&&sanity==pre+10&&!AirP6Rest());
    REQ(AirP6Capture(&w)&&w.restUsed==1&&AirP6Validate(&w));
    SaveGame();REQ(g_saveState==1);ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    REQ(LoadSettings());ContinueRun();REQ(AirP6External()&&air.phase==AIR_READY);
    REQ(AirP6Capture(&w)&&w.restUsed==1&&(airServices&AIR_CHARGED)&&!AirP6Rest());
    if(getenv("P6_TEST_READY_ONLY")){SaveGame();return g_saveState!=1;}
    REQ(AirP6OpenBench()&&StationWorkshop7()&&StationGroup7()==-1);
    Update(.1f);REQ(currentState==STATE_SAFEHOUSE);ShopLeave();REQ(currentState==STATE_PLAYING&&air.phase==AIR_READY);
    float b=battery;flashlightOn=1;advance(5,0);REQ(!flashlightOn&&fabsf(battery-b)<.001f);
    air.x=5.25f;air.y=2.48f;dirX=.65f;dirY=.76f;ApplyFov();advance(2,0);advance(1,1);
    REQ(air.phase==AIR_TRANSFER&&currentLevel==1);advance(4,0);REQ(air.phase==AIR_TRANSFER);
    advance(20,0);REQ(currentLevel==2);
    REQ(AirGetDoor(1,&d)&&d.nx==-1&&!worldMap[(int)d.y][(int)d.x]);
    REQ(AirP6Capture(&w)&&w.region==AIR_P6_WEST);
    if(air.phase==AIR_DRAFT){
        air.x=2.5f;air.y=2.55f;dirX=0;dirY=-1;ApplyFov();advance(2,0);advance(1,1);
    }
    advance(58,0);
    REQ(air.phase==AIR_LEAVE);
    air.x=5.70f;air.y=2.5f;dirX=1;dirY=0;ApplyFov();
    keys[g_bindings[ACT_MOVE_FWD]]=1;advance(35,0);keys[g_bindings[ACT_MOVE_FWD]]=0;
    REQ(air.phase==AIR_OUT&&!Blocked(posX,posY)&&posX>d.x&&dirX>.9f);
    printf("P6 station real start/entry/retreat/re-entry/seal/pressure/rest/bench/transfer %d assertions; 1F reserved=%d\n",checks,reserved);return 0;
}
