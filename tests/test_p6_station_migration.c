/* Valid old embedded P5 layout stays untouched through save/load and
 * changes to P6 only at the actual legal floor transition. */
#include "rc4_room_walk_helpers.h"
#include "airlock.h"
#include "vertical258.h"
#include "warden.h"
#include "wallet.h"
#include "entity.h"
static int n;
#define REQ(expr) do{if(!(expr)){fprintf(stderr,"migration %d %s floor=%d phase=%d gen=%u save=%d\n",__LINE__,#expr,currentLevel,air.phase,VerticalCapture(1,posX,posY).generation,g_saveState);return 1;}n++;}while(0)
static void tick(int count,int use){keys[g_bindings[ACT_INTERACT]]=use;while(count-->0)Update(.02f);}
static unsigned long long mapHash(void){
    const unsigned char *p=(const unsigned char *)worldMap;unsigned long long h=1469598103934665603ULL;
    for(size_t k=0;k<sizeof worldMap;k++){h^=p[k];h*=1099511628211ULL;}return h;
}
static void reload(void){ResetRunModeFlags();currentState=STATE_MAIN_MENU;LoadSettings();ContinueRun();}
int main(void){
    if(!getenv("CANITY_DATA_DIR"))return 2;
    (void)aim;(void)capture;Config256SetSeedOverride(1,290019);LoopQueueStart(START_NORMAL,0);StartGame();
    REQ(runInProgress&&AirP6External());
    currentLevel=1;VerticalRestore((StorySave258){3,1,0,0});Config256SetSeedOverride(1,290019);GenerateLevel();
    REQ(AirNative()&&!AirP6External()&&AirHasAnnex()&&VerticalCapture(1,posX,posY).generation==3);
    int a,b;AirDockOrigin(&a,&b);
    for(int i=0;i<MON_HUNTER_MAX;i++)monHunters[i].active=0;
    for(int i=0;i<LIGHTBEAST_MAX;i++)lightBeasts[i].active=0;
    WardenReset();ScavengerReset();
    breakerOpen=1;CircuitTick(1.2f);AirSyncGate(1.2f);
    REQ(!worldMap[b+2][a]);
    posX=a+1.65f;posY=b+2.6f;dirX=0;dirY=1;hiddenIn=-1;ApplyFov();tick(2,0);
    REQ(AirOpenMarket());
    tick(1,1);tick(160,0);REQ(air.phase==AIR_READY&&AirNative());
    AirStationWireP6 w;REQ(!AirP6Capture(&w));
    unsigned long long oldHash=mapHash();int oldSeed=roomSeedUsed;SaveGame();REQ(g_saveState==1);
    reload();REQ(currentLevel==1&&air.phase==AIR_READY&&AirNative()&&!AirP6External()&&mapHash()==oldHash&&roomSeedUsed==oldSeed);
    REQ(!AirP6Capture(&w));
    AirDockOrigin(&a,&b);air.x=5.25f;air.y=2.48f;posX=a+air.x;posY=b+air.y;dirX=.65f;dirY=.76f;ApplyFov();
    tick(2,0);tick(1,1);REQ(air.phase==AIR_TRANSFER&&currentLevel==1&&!AirP6External());
    tick(20,0);REQ(currentLevel==2&&AirP6External()&&!AirNative()&&VerticalCapture(1,posX,posY).generation==4);
    AirDoor d;REQ(AirP6Capture(&w)&&w.region==AIR_P6_WEST&&AirP6Validate(&w)&&AirGetDoor(1,&d));
    REQ((int)posX==(int)d.x&&(int)posY==(int)d.y&&w.westX==(int)d.x&&w.westY==(int)d.y);
    SaveGame();REQ(g_saveState==1);if(getenv("P6_MIGRATION_WRITE_ONLY"))return 0;
    reload();REQ(currentLevel==2&&AirP6External()&&AirP6Capture(&w)&&w.region==AIR_P6_WEST);
    REQ((int)posX==w.westX&&(int)posY==w.westY&&AirGetDoor(1,&d)&&d.nx==-1);
    printf("P6 old marker3 READY save kept map %llx/seed %d; legal motor -> marker4 F2 west tile %d,%d -> valid restore: %d assertions\n",oldHash,oldSeed,w.westX,w.westY,n);return 0;
}
