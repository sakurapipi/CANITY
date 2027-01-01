/* User-facing mode starts; use disposable profile and acknowledge the
 * real local replacement prompt (not a formal save). */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "vertical258.h"
#include "warden.h"
#include "shop.h"
#include "wallet.h"
#include "field_p4.h"
#include "system_256.h"
static int n;
#define REQ(expr) do{if(!(expr)){fprintf(stderr,"mode gate line %d %s floor=%d state=%d ext=%d phase=%d\n",__LINE__,#expr,currentLevel,currentState,AirP6External(),air.phase);return 1;}n++;}while(0)
static void fresh(int mode,int stage,int seed){
    currentState=STATE_MAIN_MENU;runInProgress=0;
    Config256SetSeedOverride(1,(unsigned)seed);LoopQueueStart(mode,stage);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
}
static void tick(int m,int use){keys[g_bindings[ACT_INTERACT]]=use;while(m-->0)Update(.02f);}
int main(void){
    if(!getenv("CANITY_DATA_DIR"))return 2;
    (void)aim;(void)capture;
    int modes[]={START_TRAINING,START_GUIDE,START_DAILY,START_STORY,START_CAMPAIGN};
    int args[]={0,0,0,1,1};
    for(int i=0;i<5;i++){
        fresh(modes[i],args[i],310345+i);
        AirStationWireP6 w;
        REQ(!AirP6External()&&!AirP6Capture(&w));
        REQ(i<2?trainingMode:i==2?dailyMode:i==3?(!protocolRun.story && currentState==STATE_MAIN_MENU && !runInProgress):campaignMode);
        int reserved=0;for(int y=1;y<MAP_HEIGHT-1;y++)for(int x=1;x<MAP_WIDTH-1;x++)reserved+=AirP6SpawnReserved(x+.5f,y+.5f);
        REQ(reserved==0);
        printf("Mode exclusion %d state=%d level=%d native=%d ext=%d\n",modes[i],currentState,currentLevel,AirNative(),AirP6External());
        /* Do not bypass a still-owned story cinematic by assigning a menu
           state; let its ordinary update finish before the next mode. */
        for(int t=0;t<240&&ProtocolCinematicActive();t++)Update(.1f);
        REQ(!ProtocolCinematicActive());
    }
    fresh(START_NORMAL,0,290019);REQ(runInProgress&&AirP6External());
    AirDoor d;REQ(AirGetDoor(0,&d));
    for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
    for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
    WardenReset();
    breakerOpen=1;for(int i=0;i<70;i++)AirSyncGate(.02f);
    posX=d.x-.62f;posY=d.y;dirX=1;dirY=0;ApplyFov();keys[g_bindings[ACT_MOVE_FWD]]=1;
    for(int n=0;n<80&&air.phase==AIR_OUT;n++){tick(1,0);}
    keys[g_bindings[ACT_MOVE_FWD]]=0;tick(2,0);
    if(air.phase!=AIR_ENTRY)fprintf(stderr,"entry diagnostic threshold=%d gap=%.2f cinematic=%d elevator=%d breaker=%d pos %.2f %.2f door %.2f %.2f flags %d %d %d\n",AirAtThreshold(),AirEntryOpening(),ProtocolCinematicActive(),Sys256ClassicElevatorActive(),breakerOpen,posX,posY,d.x,d.y,dailyMode,campaignMode,protocolRun.story);
    REQ(air.phase==AIR_ENTRY);
    air.x=1.35f;air.y=2.5f;dirX=0;dirY=1;ApplyFov();tick(2,0);tick(1,1);tick(150,0);
    REQ(air.phase==AIR_READY);
    sanity=SanityMax()-15;REQ(AirP6Rest());WalletAddRun(500);battery=5;
    air.x=CounterSlotX(4);air.y=2.8f;dirX=0;dirY=-1;ApplyFov();tick(2,0);tick(1,1);tick(1,0);tick(1,1);
    REQ(airServices&AIR_CHARGED);REQ(sanity==SanityMax() && battery==5);
    REQ(!CounterRestoreCost());AirStationWireP6 w;REQ(AirP6Capture(&w)&&w.restUsed==1);
    SaveGame();REQ(g_saveState==1);
    fresh(START_NORMAL,0,290062);REQ(runInProgress&&AirP6External()&&air.phase==AIR_OUT&&currentLevel==1);
    REQ(AirP6Capture(&w)&&w.restUsed==0&&w.skipPending==0&&w.region==AIR_P6_MAZE&&!airServices&&!AirThreatCount()&&!AirP6ChargeFocused());
    REQ(!AirP6Rest()&&CounterRow()==-1&&!breakerOpen&&AirEntryOpening()==0&&!AirGetDoor(1,NULL));
    REQ(!FieldP4Resolved());
    currentLevel=8;air.span=36;Config256SetSeedOverride(1,291008);GenerateLevel();
    REQ(AirP6External()&&AirP6Capture(&w)&&w.eastX==-1&&w.westX>0&&!AirHasAnnex());
    int r=0;for(int y=0;y<MAP_HEIGHT;y++)for(int x=0;x<MAP_WIDTH;x++)r+=!!AirReserved(x,y);
    REQ(r==4);
    air.phase=AIR_READY;air.x=5.5f;air.y=2.5f;AirAfterSwap();tick(55,0);
    REQ(air.phase==AIR_LEAVE);
    air.x=5.7f;air.y=2.5f;dirX=1;dirY=0;ApplyFov();keys[g_bindings[ACT_MOVE_FWD]]=1;
    for(int t=0;t<100&&air.phase==AIR_LEAVE;t++)AirTick(.02f);
    keys[g_bindings[ACT_MOVE_FWD]]=0;
    REQ(air.phase==AIR_OUT&&AirP6Capture(&w)&&w.eastX==-1);
    printf("P6 modes + terminal F8 + fresh second expedition: %d native assertions\n",n);return 0;
}
