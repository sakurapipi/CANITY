/* Test-only linker wraps actual landing validator to force an invalid
 * generated destination once; no production failure knob or user saves. */
#include "game.h"
#include "airlock.h"
#include "common.h"
#include "config_256.h"
#include "world_api.h"
#include "loop_api.h"
#include "loop_private.h"
#include "state.h"
#include "save.h"
#include "wallet.h"
#include "skills.h"
#include "shop.h"
#include "warden.h"
#include "plat.h"
#include "present_api.h"
#include "render.h"
#include "entity.h"
#include "run_stats.h"
#include "protocol.h"
#include "tactical_tools.h"
static int physical[256],focused=1,forceInvalid,checks;
int __wrap_PlatFocused(void){return focused;}
int __wrap_PlatMinimized(void){return 0;}
int __wrap_PlatKeyDown(int k){return k>0&&k<256?physical[k]:0;}
void __wrap_PlatShowCursor(int v){(void)v;}
void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
int __real_GrowthGeneratedLanding(void);
int __wrap_GrowthGeneratedLanding(void){return forceInvalid?0:__real_GrowthGeneratedLanding();}
#define REQ(expr) do{if(!(expr)){fprintf(stderr,"station edges line %d %s floor=%d phase=%d t=%.3f state=%d\n",__LINE__,#expr,currentLevel,air.phase,air.time,currentState);return 1;}checks++;}while(0)
static void press(int key){physical[key]=1;CanityKeyDown(key,0);}
static void lift(int key){physical[key]=0;CanityKeyUp(key);}
static void frames(int n){while(n-->0){PollInput();Update(.02f);}}
static void aimCabin(float x,float y,float dx,float dy){air.x=x;air.y=y;dirX=dx;dirY=dy;ApplyFov();frames(2);}
static void east(void){aimCabin(5.25f,2.48f,.65f,.76f);}
int main(void){
    if(!getenv("CANITY_DATA_DIR"))return 2;
    Config256SetSeedOverride(1,290019);LoopQueueStart(START_NORMAL,0);StartGame();
    REQ(runInProgress&&currentState==STATE_PLAYING&&AirP6External());
    for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
    for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
    WardenReset();ScavengerReset();
    breakerOpen=1;for(int i=0;i<70;i++)AirSyncGate(.02f);
    AirDoor d;REQ(AirGetDoor(0,&d));
    posX=d.x-.62f;posY=d.y;dirX=1;dirY=0;ApplyFov();int walk=g_bindings[ACT_MOVE_FWD];press(walk);
    for(int n=0;n<80&&air.phase==AIR_OUT;n++){frames(1);}
    lift(walk);frames(2);
    REQ(air.phase==AIR_ENTRY);
    /* The non-spatial survival role is routed through real ProtocolActivate;
       stone input uses its actual resource and cabin-local flight. */
    REQ(protocolRun.role==0);stamina=30;float abilitySanity=sanity;
    int ability=g_bindings[ACT_DECOY],throwKey=g_bindings[ACT_THROW];
    press(ability);frames(1);lift(ability);frames(1);
    REQ(ProtocolAbilityRemaining()>0&&protocolRun.cooldown>0&&sanity<abilitySanity&&stamina>30);
    bottles=3;throwSelected=1;int startThrows=totalThrown;
    aimCabin(3.2f,2.5f,1,0);press(throwKey);frames(12);lift(throwKey);frames(1);
    REQ(InventoryCount(1)==2&&totalThrown==startThrows+1);
    int local=0;for(int i=0;i<MAX_SHOTS;i++)local+=AirP6StoneAt(i,NULL,NULL,NULL);
    REQ(local>0);
    frames(35);aimCabin(1.60f,2.5f,-1,0);
    press(throwKey);frames(12);lift(throwKey);frames(5);
    REQ(InventoryCount(1)==1&&totalThrown==startThrows+2);
    int mapped=0;for(int i=0;i<MAX_SHOTS;i++)if(shot[i].kind==1&&shot[i].x>1&&shot[i].x<MAP_WIDTH-1&&fabsf(shot[i].y-d.y)<.8f)mapped++;
    REQ(mapped>0);
    aimCabin(1.35f,2.5f,0,1);
    int use=g_bindings[ACT_INTERACT],right=g_bindings[ACT_MOVE_RIGHT],cancel=g_bindings[ACT_MENU_CANCEL];
    press(use);frames(1);lift(use);frames(130);REQ(air.phase==AIR_READY);
    protocolRun.cooldown=0;float sealedSanity=sanity;int sealedStone=InventoryCount(1);
    press(ability);frames(2);lift(ability);press(throwKey);frames(12);lift(throwKey);frames(2);
    REQ(protocolRun.cooldown==0&&fabsf(sanity-sealedSanity)<.01f&&InventoryCount(1)==sealedStone);
    REQ(AirP6OpenBench()&&currentState==STATE_SAFEHOUSE);
    press(ability);frames(2);lift(ability);press(throwKey);frames(12);lift(throwKey);frames(2);
    REQ(protocolRun.cooldown==0&&InventoryCount(1)==sealedStone);
    ShopLeave();
    WalletAddRun(500);battery=5;int gold=WalletRun();float old=battery;
    aimCabin(CounterSlotX(4),2.8f,0,-1);REQ(CounterRow()==4);
    press(use);frames(1);lift(use);frames(1);REQ(AirP6ChargeFocused());
    float x=air.x,y=air.y;press(right);frames(4);
    REQ(fabsf(air.x-x)<.002f&&fabsf(air.y-y)<.002f);
    press(cancel);frames(1);lift(cancel);frames(3);
    REQ(currentState==STATE_PLAYING&&WalletRun()==gold&&battery==old);
    REQ(fabsf(air.x-x)<.002f&&fabsf(air.y-y)<.002f);
    lift(right);frames(2);REQ(!AirP6ChargeFocused());
    press(use);frames(1);REQ(AirP6ChargeFocused());
    focused=0;frames(5);focused=1;frames(5);
    REQ(WalletRun()==gold&&battery==old&&!(airServices&AIR_CHARGED));
    lift(use);frames(3);REQ(!AirP6ChargeFocused());
    skillRank[SK_SHORTCUT]=1;REQ(GrowthCanSkipFloor(2));int startSeed=roomSeedUsed,nx=(int)d.x,ny=(int)d.y;
    int sprint=g_bindings[ACT_SPRINT];
    east();press(sprint);press(use);frames(1);REQ(air.phase==AIR_READY);
    lift(use);frames(1);press(use);frames(1);REQ(air.phase==AIR_TRANSFER&&currentLevel==1&&!shortcutUsed);
    AirStationWireP6 w;REQ(AirP6Capture(&w)&&w.skipPending==1&&AirExitOpening()==0&&AirEntryOpening()==0);
    lift(use);lift(sprint);frames(4);REQ(air.phase==AIR_TRANSFER);
    forceInvalid=1;frames(20);forceInvalid=0;
    REQ(currentLevel==1&&roomSeedUsed==startSeed&&air.phase==AIR_READY&&!shortcutUsed&&WalletRun()==gold);
    REQ(AirGetDoor(0,&d)&&(int)d.x==nx&&(int)d.y==ny);
    REQ(AirP6Capture(&w)&&!w.skipPending);
    east();press(sprint);press(use);frames(1);REQ(air.phase==AIR_READY);
    lift(use);frames(1);press(use);frames(1);REQ(air.phase==AIR_TRANSFER);
    lift(use);lift(sprint);frames(20);
    REQ(currentLevel==3&&shortcutUsed&&AirP6Capture(&w)&&w.region==AIR_P6_WEST&&!w.skipPending);
    REQ(WalletRun()==gold&&!GrowthCanSkipFloor(4));
    printf("P6 station actual input blur/cancel + failed/successful legal shortcut %d checks\n",checks);return 0;
}
