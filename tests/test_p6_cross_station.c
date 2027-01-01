/* Run against the merged Preview 6 native build, not the isolated combat base. */
/* Preview 6: gameplay chain test, with a disposable data directory.
 * Uses production start, gate sync, Update, input bindings and wallet.
 * Test-only placement replaces a long seed walk. Does not claim visual QA. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "station_geometry_p6.h"
#include "shop.h"
#include "station7.h"
#include "bench.h"
#include "upgrade_run.h"
#include "run_rewards.h"
#include "environment_facility_p1.h"
#include "protocol.h"
#include "phase.h"
#include "relics.h"
#include "control_effect.h"
#include "tactical_256.h"
#include "combat_p6_wire.h"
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
    WardenReset();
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
    advance(2,0);
    REQ(AirThreatCount()>=9 && AirFollowerAt(5,NULL,NULL) && AirFollowerAt(6,NULL,NULL)&&AirFollowerAt(8,NULL,NULL)&&AirFollowerAt(9,NULL,NULL));
    REQ(AirP6WardenWitness());
    REQ(AirP6Capture(&w)&&AirP6Validate(&w)&&w.special[0].entered);
    float sx=mx,sy=my,gain=1;REQ(AirP6Acoustic(&sx,&sy,&gain)==1&&gain<1.f);
    SaveGame();REQ(g_saveState==1);ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    REQ(LoadSettings());ContinueRun();REQ(air.phase==AIR_ENTRY&&AirThreatCount()>=9);
    air.x=1.35f;air.y=2.5f;dirX=0;dirY=1;ApplyFov();advance(2,0);advance(1,1);REQ(air.phase==AIR_SEAL);
    advance(50,0);REQ(air.phase==AIR_PRESSURE);
    sx=mx;sy=my;gain=1;REQ(AirP6Acoustic(&sx,&sy,&gain)==0);
    advance(60,0);REQ(air.phase==AIR_PRESSURE&&AirFollowerStunned(0)&&AirFollowerStunned(5));
    CanityKeyDown('T',0);CanityKeyUp('T');
    REQ(AirShopPending()&&currentState==STATE_PLAYING);
    advance(320,0);REQ(air.phase==AIR_READY&&!flashlightOn&&!AirThreatCount());
    REQ(ShopStationDetail() && shopRow==0 && !AirShopPending());
    CanityKeyDown('T',0);CanityKeyUp('T');advance(2,0);REQ(currentState==STATE_PLAYING);
    WalletAddRun(1000);battery=5;float oldB=battery;int oldG=WalletRun();
    /* P7-A: the south counter has exactly four goods. The same X on
       opposite walls must never activate the wrong service. */
    for(int i=0;i<4;i++){
        air.x=StationTrayX(i);air.y=2.5f;dirX=0;dirY=1;ApplyFov();advance(2,0);
        REQ(CounterRow()==i && AirStationFace()<0);
    }
    air.x=CounterSlotX(4);air.y=2.8f;dirX=0;dirY=-1;ApplyFov();advance(2,0);REQ(CounterRow()==4);
    sanity=SanityMax();battery=BatteryMax();advance(1,1);REQ(!AirP6ChargeFocused()&&WalletRun()==oldG&&battery==BatteryMax()&&!(airServices&AIR_CHARGED));
    advance(1,0);battery=oldB;sanity-=19;
    advance(1,1);REQ(AirP6ChargeFocused()&&WalletRun()==oldG&&battery==oldB);
    advance(1,0);float beforeU=air.x,beforeV=air.y;
    keys[g_bindings[ACT_MOVE_RIGHT]]=1;advance(5,0);REQ(fabsf(air.x-beforeU)<.001f&&fabsf(air.y-beforeV)<.001f);
    keys[g_bindings[ACT_MOVE_RIGHT]]=0;advance(1,0);advance(1,1);
    REQ(battery==BatteryMax()&&sanity==SanityMax()&&WalletRun()==oldG-100&&(airServices&AIR_CHARGED));
    advance(2,0);REQ(!AirP6ChargeFocused());
    sanity=SanityMax();REQ(!AirP6Rest());sanity-=14;float pre=sanity;
    air.x=StationFaceAt(ST_REST).x;air.y=2.7f;dirX=0;dirY=-1;ApplyFov();advance(2,0);
    REQ(AirP6Terminal()==1&&!AirP6RestUsed());
    advance(1,1);advance(2,0);REQ(AirP6RestUsed()&&sanity==pre+10&&!AirP6Rest());
    air.x=StationFaceAt(ST_TUNE).x;advance(2,0);REQ(AirP6Terminal()==2);advance(1,1);
    REQ(StationWorkshop7() && StationGroup7()==P7_BADGE);
    CanityKeyDown(VK_ESCAPE,0);CanityKeyUp(VK_ESCAPE);advance(2,0);
    REQ(StationWorkshop7() && StationGroup7()==-1);
    CanityKeyDown(VK_ESCAPE,0);CanityKeyUp(VK_ESCAPE);advance(2,0);
    air.x=StationFaceAt(ST_BENCH).x;advance(2,0);REQ(AirP6Terminal()==0);advance(1,1);
    REQ(StationWorkshop7()&&StationGroup7()==-1);
    CanityKeyDown(VK_ESCAPE,0);CanityKeyUp(VK_ESCAPE);advance(2,0);
    REQ(AirP6Capture(&w)&&w.restUsed==1&&AirP6Validate(&w));
    SaveGame();REQ(g_saveState==1);ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    REQ(LoadSettings());ContinueRun();REQ(AirP6External()&&air.phase==AIR_READY);
    REQ(AirP6Capture(&w)&&w.restUsed==1&&(airServices&AIR_CHARGED)&&!AirP6Rest());
    WalletAddRun(30000);
    air.x=CounterSlotX(5);air.y=2.45f;dirX=0;dirY=-1;ApplyFov();advance(3,0);
    int bankStart=WalletBank(),cashStart=WalletRun(),net=CounterBankNet();
    REQ(CounterRow()==5 && net>0 && CounterBankProgress()==0);
    advance(22,1);REQ(CounterBankProgress()>.35f && CounterBankProgress()<.45f);
    advance(2,0);REQ(CounterBankProgress()==0 && WalletBank()==bankStart && WalletRun()==cashStart);
    advance(80,1);REQ(CounterBankProgress()==1 && WalletBank()==bankStart+net && WalletRun()==cashStart-cashStart/5);
    advance(3,0);advance(90,1);advance(3,0);REQ(WalletBank()==bankStart+net);
    CanityKeyDown('T',0);CanityKeyUp('T');
    REQ(ShopStationDetail() && ShopPageCount()==0);
    CanityKeyDown(VK_TAB,0);CanityKeyUp(VK_TAB);
    REQ(ShopStationDetail());
    ShopLeave();advance(2,0);
    /* The merchant opens the very same detail view without rotating the camera. */
    air.x=3.5f;air.y=2.5f;dirX=0;dirY=1;ApplyFov();advance(2,0);
    REQ(CounterRow()==6);advance(1,1);advance(2,0);
    REQ(ShopStationDetail() && dirX==0 && dirY==1);
    ShopStockSnapshot beforeRefresh,refreshed,reopened;
    ShopCaptureStock(&beforeRefresh);
    ShopLeave();advance(2,0);
    int buy=-1;
    for(int i=0;i<SHOP_OFFERS;i++)if(ShopCanBuyProduct(i)){buy=i;break;}
    REQ(buy>=0);
    air.x=StationTrayX(buy);advance(2,0);
    int startCash=WalletRun(),price=ShopPriceAt(buy),heldStock=ShopStockCount(buy);
    advance(1,1);advance(2,0);
    if(ShopStationPending(buy)){
        REQ(WalletRun()==startCash);
        advance(1,1);advance(2,0);
    }
    REQ(WalletRun()==startCash-price && ShopStockCount(buy)==heldStock+1);
    AirRequestShop();REQ(ShopStationDetail() && shopRow==buy && ShopCooldownOf(buy)>0);
    ShopActivate();REQ(WalletRun()==startCash-price && !ShopCanBuyProduct(buy));
    REQ(ShopRefreshAvailable());
    StationToggle7(buy);REQ(StationKeep7()==buy);
    int paid=0,quote7=StationRefund7(NULL,&paid);
    REQ(paid==price && quote7==price*3/10);
    ShopRefresh();ShopCaptureStock(&refreshed);
    REQ(refreshed.offers[buy]==beforeRefresh.offers[buy] && ShopPriceAt(buy)==price);
    REQ(!ShopRefreshAvailable() && shopRefreshUsed && g_saveState==1);
    for(int i=0;i<SHOP_OFFERS;i++)if(refreshed.offers[i]==beforeRefresh.offers[buy])REQ(refreshed.cooldown[i]>0);
    ShopRefresh();ShopLeave();advance(2,0);AirRequestShop();ShopCaptureStock(&reopened);
    REQ(!memcmp(refreshed.offers,reopened.offers,sizeof refreshed.offers) && !ShopRefreshAvailable());
    ShopLeave();advance(2,0);
    SaveGame();REQ(g_saveState==1);ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    REQ(LoadSettings());ContinueRun();advance(2,0);AirRequestShop();ShopCaptureStock(&reopened);
    REQ(ShopStationDetail() && !ShopRefreshAvailable() && shopRefreshUsed);
    REQ(!memcmp(refreshed.offers,reopened.offers,sizeof refreshed.offers));
    REQ(refreshed.discount==reopened.discount && refreshed.discountRow==reopened.discountRow);
    ShopLeave();advance(2,0);
    air.x=ST_RETURN_X;dirX=0;dirY=1;ApplyFov();advance(2,0);
    REQ(CounterRow()==7);
    advance(1,1);advance(2,0);
    REQ(ShopStationDetail() && StationOption7()==2 && StationRefund7(NULL,NULL)==quote7);
    int cash7=WalletRun();
    ShopActivate();REQ(StationNotice7(2) && WalletRun()==cash7);
    ShopActivate();REQ(WalletRun()==cash7+quote7 && ShopStockCount(buy)==heldStock);
    REQ(!StationReturn7() && !StationRefund7(NULL,NULL));
    ShopLeave();advance(2,0);
    air.x=StationFaceAt(ST_TUNE).x;dirX=0;dirY=-1;ApplyFov();advance(2,0);advance(1,1);advance(1,0);
    REQ(StationWorkshop7() && StationGroup7()==P7_BADGE);
    WalletAddRun(10000);int roleBefore=WalletRun();
    shopRow=0;ShopActivate();
    REQ(ProtocolNodeOwned(0)&&WalletRun()==roleBefore-ProtocolNodeCost(0));
    roleBefore=WalletRun();shopRow=2;ShopActivate();
    REQ(ProtocolNodeOwned(2)&&WalletRun()==roleBefore-ProtocolNodeCost(2));
    ShopLeave();advance(2,0);
    int oldBench=g_bindings[ACT_UPGRADE];g_bindings[ACT_UPGRADE]=VK_F3;
    CanityKeyDown(VK_F3,0);CanityKeyUp(VK_F3);g_bindings[ACT_UPGRADE]=oldBench;
    REQ(ShopStationDetail());ShopLeave();advance(2,0);
    air.x=StationFaceAt(ST_BENCH).x;dirX=0;dirY=-1;ApplyFov();advance(2,0);advance(1,1);advance(1,0);
    REQ(StationWorkshop7() && StationGroup7()==-1);
    Update(.1f);REQ(currentState==STATE_SAFEHOUSE);
    for(int i=0;i<P7_BADGE;i++){
        REQ(shopRow==i);ShopActivate();REQ(StationGroup7()==i && shopRow==0);
        int before=WalletRun(),cost=RunUpgCost(i),rank=RunUpgLevel(i);
        CanityKeyDown(VK_RETURN,0);CanityKeyUp(VK_RETURN);
        REQ(RunUpgLevel(i)==rank+1&&WalletRun()==before-cost&&g_saveState==1);
        CanityKeyDown(VK_ESCAPE,0);CanityKeyUp(VK_ESCAPE);
        CanityKeyDown(VK_DOWN,0);CanityKeyUp(VK_DOWN);
    }
    shopRow=P7_MASK;ShopActivate();
    int benchBefore=WalletRun();shopRow=3;ShopActivate();
    REQ(BenchHas(BENCH_COMPOSURE)&&WalletRun()==benchBefore-BenchNodeCost(BENCH_COMPOSURE));
    REQ(!BenchCanBuy(BENCH_THICK_SKIN));
    benchBefore=WalletRun();
    shopRow=1;ShopActivate();REQ(StationPart7(P7_MASK)==1);
    shopRow=2;ShopActivate();REQ(StationPart7(P7_MASK)==2);
    shopRow=1;ShopActivate();REQ(StationPart7(P7_MASK)==1 && WalletRun()==benchBefore-240);
    ShopLeave();REQ(currentState==STATE_PLAYING&&air.phase==AIR_READY);
    SaveGame();REQ(g_saveState==1);ResetRunModeFlags();currentState=STATE_MAIN_MENU;REQ(LoadSettings());ContinueRun();
    REQ(air.phase==AIR_READY&&ProtocolNodeOwned(2)&&BenchHas(BENCH_COMPOSURE)&&WalletRun()==benchBefore-240);
    REQ(StationPart7(P7_MASK)==1 && StationPartOwned7(P7_MASK,2) && !StationRefund7(NULL,NULL));
    for(int i=0;i<P7_BADGE;i++)REQ(RunUpgLevel(i)==1);
    REQ(WalletBank()==bankStart+net && (airServices&AIR_BANKED));
    REQ(StationIntel7(2)==P7_GRID);
    float b=battery;flashlightOn=1;advance(5,0);REQ(!flashlightOn&&fabsf(battery-b)<.001f);
    air.x=5.25f;air.y=2.48f;dirX=.65f;dirY=.76f;ApplyFov();advance(2,0);advance(1,1);
    REQ(air.phase==AIR_TRANSFER&&currentLevel==1);advance(4,0);REQ(air.phase==AIR_TRANSFER);
    advance(20,0);REQ(currentLevel==2);
    REQ(AirGetDoor(1,&d)&&d.nx==-1&&!worldMap[(int)d.y][(int)d.x]);
    REQ(AirP6Capture(&w)&&w.region==AIR_P6_WEST);
    REQ(air.phase!=AIR_DRAFT&&currentState!=STATE_SKILL_PICK);
    if(air.phase==AIR_DRAFT){
        air.x=2.5f;air.y=2.55f;dirX=0;dirY=-1;ApplyFov();advance(2,0);advance(1,1);
    }
    advance(58,0);
    REQ(air.phase==AIR_LEAVE);
    air.x=5.70f;air.y=2.5f;dirX=1;dirY=0;ApplyFov();
    keys[g_bindings[ACT_MOVE_FWD]]=1;advance(35,0);keys[g_bindings[ACT_MOVE_FWD]]=0;
    REQ(air.phase==AIR_OUT&&!Blocked(posX,posY)&&posX>d.x&&dirX>.9f);
    /* The plate grants -7s on top of 42s. P6 paid another -3s via the retired tuning lane. */
    REQ(RunUpgLevel(RUN_UPG_ROLE)==0);
    float sanityBefore=sanity;ProtocolActivate();REQ(fabsf(protocolRun.cooldown-35)<.001f&&sanity<sanityBefore);
    PhaseGive();REQ(PhaseTryPlace());int left=phaseCharges;
    monHunters[0]=(Monster){.active=1,.x=phaseX,.y=phaseY};
    REQ(!PhaseTryTeleport()&&phaseCharges==left&&phasePlaced&&!Tact256PhaseCooldownLeft());monHunters[0].active=0;
    /* Keep purchased build intact while a fresh F5 gate is rejected before
       its two prerequisites have been completed. */
    int gotGate=0;
    for(int seed=100;seed<300&&!gotGate;seed++){
        currentLevel=5;Config256SetSeedOverride(1,seed);GenerateLevel();
        gotGate=Env256SpatialGateState()->active;
    }
    REQ(gotGate&&BenchHas(BENCH_COMPOSURE)&&StationPart7(P7_MASK)==1&&ProtocolNodeOwned(2));
    const EnvSpatialGate *g=Env256SpatialGateState();posX=g->ax;posY=g->ay;stamina=80;char why[128];int uses=g->usesLeft;
    REQ(!EnvP5GateReady(posX,posY,why,sizeof why)&&!Env256SpatialGateTrigger(posX,posY,why,sizeof why)&&stamina==80&&g->usesLeft==uses&&g->cooldown<=0);
    printf("P6 station cross-route %d assertions; 1F reserved=%d\n",checks,reserved);return 0;
}
