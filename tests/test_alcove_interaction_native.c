/* Native offscreen alcove interactions. Compile with the game's normal object
 * set and --wrap for the three UI cursor functions and PlatFocused (see below).
 * Always point CANITY_DATA_DIR to a fresh, isolated directory. */
#include "vertical258.h"
#include "game.h"
#include "config_256.h"
#include "spatial_anchor.h"
#include "environment_256.h"
#include "system_256.h"
#include "interaction.h"
#include "wrist_target.h"
#include "lockbox.h"
#include "tactical_256.h"
#include "item_effects.h"
#include "world_api.h"
#include "player_api.h"
#include "present_api.h"
#include "loop_api.h"
#include "loop_private.h"
#include "room_theme.h"
#include "state.h"
#include "spider.h"
#include "warden.h"
#include "mimic.h"
#include "save.h"
#include "core_rng.h"
#include "entity.h"
#include "wallet.h"
#include "cell_meta.h"
#include "map_rooms.h"
#include "events.h"
#include "threat_tier.h"
#include "predatory_256.h"
#include "event_runtime.h"
#include "plat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void __wrap_PlatShowCursor(int yes){(void)yes;}
void __wrap_PlatSetCapture(int yes){(void)yes;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
int __wrap_PlatFocused(void){return 1;}
static int assertions, failures;
#define CHECK(expr, label) do {++assertions;if(!(expr)){++failures;fprintf(stderr,"FAIL line=%d: %s\n",__LINE__,label);}}while(0)

static void quiet_area(void) {
    memset(monHunters,0,sizeof monHunters);memset(lightBeasts,0,sizeof lightBeasts);
    SpiderReset();WardenReset();CollectorReset();ScavengerReset();MimicReset();
    EventClearFloor();
}

static int start_floor(int marker,int level,unsigned seed) {
    if(lockActive)CloseLockOverlay();
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    if(currentState!=STATE_PLAYING)return 0;
    /* Historical generators predate the deck metadata in v50. */
    if(marker<CANITY_MAPGEN_256_DENSE)VerticalNewRun(0);
    CanitySetRuleVersion(marker?CANITY_RULES_256_RC1:CANITY_RULES_LEGACY);
    g_c256.mapGenVersion=marker;
    Config256SetSeedOverride(1,seed);
    currentLevel=level;GenerateLevel();Config256SetSeedOverride(0,0);
    /* Exercise the alternate probe from a rebindable keyboard key without
       depending on physical mouse-button polling in an offscreen process. */
    g_bindings[ACT_CANCEL_CHARGE]='V';
    CanityKeyUp(g_bindings[ACT_INTERACT]);CanityKeyUp('V');
    return g_c256.mapGenVersion==marker;
}

/* Controlled starting stance on a generated walkable approach; the actual
 * enter/leave/repair/lock/search still use the game's public input dispatch. */
static void stand_at(const SpatialAnchor *a) {
    posX=a->approachX;posY=a->approachY;
    float r=hypotf(a->x-posX,a->y-posY);
    dirX=(a->x-posX)/r;dirY=(a->y-posY)/r;planeX=-dirY*.66f;planeY=dirX*.66f;
    CanityKeyUp(g_bindings[ACT_INTERACT]);Update(.016f);
}
static void down(void){CanityKeyDown(g_bindings[ACT_INTERACT],0);Update(.01f);}
static void up(void){CanityKeyUp(g_bindings[ACT_INTERACT]);Update(.01f);}
static void pulse(void){down();up();}
static int same(float a,float b){return fabsf(a-b)<.0001f;}

static int hide_walk(const SpatialAnchor *a) {
    const int i=a->slotIndex;
    if(hideSpots[i].broken || Blocked(a->approachX,a->approachY))return 0;
    stand_at(a);
    if(hoverKind!=0 || hideSpotNear!=i)return 0;
    CHECK(SpatialAnchorCanInteract(posX,posY,a),"generated hide approach reachable");
    dirX=-dirX;dirY=-dirY;Update(.016f);
    CHECK(hideSpotNear!=i,"looking away does not focus recessed cover");
    stand_at(a);
    pulse();
    CHECK(hiddenIn==i && same(posX,a->approachX) && same(posY,a->approachY) && !Blocked(posX,posY),"E hides at outward-facing legal cabinet mouth (not inside its solid geometry)");
    if(hiddenIn!=i)return 0;
    /* Close the sole opening to exercise a temporarily obstructed landing.
       Restore this controlled geometry after the actual E attempts. */
    int mx=(int)a->approachX,my=(int)a->approachY;
    int old=worldMap[my][mx];
    worldMap[my][mx]=1;
    float dontX=-123.f,dontY=456.f;
    CHECK(!Env256FindEmergencyExitSpot(i,&dontX,&dontY) && same(dontX,-123.f) && same(dontY,456.f),
          "sealed wall mouth cannot yield a forced-ejection landing across a wall");
    pulse();
    CHECK(hiddenIn==i && same(posX,a->approachX) && same(posY,a->approachY),"blocked sole exit does not teleport player through wall");
    worldMap[my][mx]=old;
    pulse();
    CHECK(hiddenIn==-1 && !Blocked(posX,posY) &&
          same(posX,a->approachX) && same(posY,a->approachY),"cleared opening restores E exit at its corridor approach");
    if(hiddenIn!=-1)return 0;

    /* Broken-state fixture; actual repair operation, wallet and reentry are
       driven by E, rather than writing the success state from the test. */
    hideSpots[i].broken=1;hideRepairCount=0;carryGold=600;
    stand_at(a);pulse();
    CHECK(hideSpots[i].broken && WalletRun()==600 && !Tact256EnvActive(),"quick press cancels recess repair without fee");
    down();
    CHECK(Tact256EnvActive() && Tact256EnvCurrentKind()==ENV_WRENCH_REPAIR_COVER &&
          hideSpots[i].broken && WalletRun()==600,
          "release then immediately press starts a new repair hold");
    for(int t=0;t<245;t++)Update(.01f);
    CHECK(hideSpots[i].broken && WalletRun()==600,"2.46 second hold is not enough");
    for(int t=0;t<16;t++)Update(.01f);
    CHECK(!hideSpots[i].broken && WalletRun()==350 && hideRepairCount==1,"recess repair charges normal 250 exactly once");
    up();
    printf("hide f%d slot%d axis%.0f entry / blocked exit / repaired, door(%.2f %.2f), object(%.2f %.2f)\n",
           currentLevel,i,a->yawDeg,a->approachX,a->approachY,a->x,a->y);
    return 1;
}

/* Fresh real map, real input edges and full frames: do not spawn the pursuer
 * manually, inject alerts, warp its body or synthesize the final grab. */
static int cabinet_hunt(int tier,int threshold){
    for(int floor=1;floor<=4;floor++){
        if(!start_floor(CANITY_MAPGEN_256_DENSE,floor,31))continue;
        quiet_area();ThreatTierRestore(1,tier,4.f*tier);
        for(int i=0;i<hideSpotCount;i++){
            const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_HIDESPOT,i);
            if(!a || !a->recess || hideSpots[i].broken || Blocked(a->approachX,a->approachY))continue;
            stand_at(a);if(hideSpotNear!=i || hoverKind!=0)continue;
            for(int j=1;j<=threshold;j++){
                stand_at(a);pulse();CHECK(hiddenIn==i,"E hides once per press");
                if(hiddenIn!=i)return 0;
                if(j==1){
                    float center=atan2f(dirY,dirX);
                    for(int k=0;k<15;k++)CanityMouseLook(120,0);
                    CHECK(fabsf(remainderf(atan2f(dirY,dirX)-center,6.2831853f)-.959931f)<.002f,
                          "embedded cabinet clamps right view to 55 degrees of entrance");
                    for(int k=0;k<30;k++)CanityMouseLook(-120,0);
                    CHECK(fabsf(remainderf(atan2f(dirY,dirX)-center,6.2831853f)+.959931f)<.002f,
                          "embedded cabinet clamps left view and cannot wrap around");
                }
                if(j<threshold){
                    CHECK(!ScavengerActive(),"not summoned by single or duplicate frames");
                    pulse();CHECK(hiddenIn==-1,"full E exit between counted entries");
                }
            }
            CHECK(ScavengerActive(),"repeated independent hide entries summon the scavenger");
            int warning=0;float previousSanity=sanity;
            for(int k=0;k<3600 && hiddenIn>=0 && ScavengerActive();k++){
                Update(1.f/120.f);if(ScavengerWarnT()>0)warning=1;
            }
            fprintf(stderr,"cabinet route tier=%d F%d slot%d threshold=%d remaining=%d active=%d warned=%d hp=%.1f pos=%.2f,%.2f\n",
                    tier,floor,i,threshold,hiddenIn,ScavengerActive(),warning,sanity,posX,posY);
            CHECK(warning,"scavenger physically arrived and telegraphed the pull");
            CHECK(hiddenIn==-1 && !ScavengerActive() && sanity<previousSanity,"actual grab ejects and resolves once");
            CHECK(!Blocked(posX,posY) && (int)posX==(int)a->approachX && (int)posY==(int)a->approachY,
                  "land on the walkable public side, not inside the cabinet or an adjacent corridor");
            CHECK(hideSpots[i].broken,"cover broke after safe ejection");
            Update(.02f);CHECK(!ScavengerActive(),"no next-frame resummon");
            for(int h=0;h<hideSpotCount;h++){
                const SpatialAnchor *other=SpatialAnchorFind(ANCHOR_HIDESPOT,h);
                if(other && !other->recess){
                    CHECK(Env256HideYawDelta(h,.1f,6.28f)==6.28f,"freestanding hides retain full turn");
                    break;
                }
            }
            return 1;
        }
    }
    return 0;
}

/* Open an actual lock overlay and let its stationary world age normally.
 * Lock input cannot be exploited to stop the scavenger's anti-camping alert. */
static void unlocked_clock(void){
    if(!start_floor(CANITY_MAPGEN_256_DENSE,1,31)){CHECK(0,"live lock floor");return;}
    quiet_area();Pred256ResetFloor();
    int slot=-1;
    for(int j=0;j<containerCount;j++)if(containers[j].active && !containers[j].searched){
        slot=j;break;
    }
    if(slot<0){CHECK(0,"actual crate available");return;}
    Container *box=&containers[slot];
    box->locked=1;box->lockType=LOCK_TYPE_DIAL;
    LockOpenFor(slot,box->lockType);CHECK(lockActive,"actual combination lock overlay opens");
    for(int t=0;t<1250;t++)Update(.02f);
    CHECK(lockActive && Pred256ScavAlert()>2.f,"stationary 25s in the open lock advances the anti-camping alert");
    float before=Pred256ScavAlert();
    currentState=STATE_PAUSED;
    for(int t=0;t<250;t++)Update(.02f);
    CHECK(Pred256ScavAlert()==before,"true ESC pause still freezes scavenger alert");
    currentState=STATE_PLAYING;CloseLockOverlay();
}
static int uis(int n){return n*winH/600;}
static int solve_dial(int code) {
    /* Use the same displayed digit cells as the native lock hit tester, not
       a direct unlock helper. Known code is a deterministic test oracle. */
    const int box=uis(96),gap=uis(34),total=3*box+2*gap;
    const int xx=(winW-total)/2+box/2, yy=(winH-uis(440))/2+uis(122)+box/2;
    for(int d=0;d<3 && lockActive;d++){
        int n=(code>>(4*d))&7;
        if(!d && !(code&0x777))n=8; /* even an all-zero dial needs a user turn */
        for(int k=0;k<n && lockActive;k++)LockClick(xx+d*(box+gap),yy);
    }
    return !lockActive;
}
static int chest_walk(const SpatialAnchor *a) {
    const int i=a->slotIndex;
    Container *c=&containers[i];
    if(c->searched || c->mimicHost || RoomThemeVaultChest(i) ||
       (c->locked && c->lockType!=LOCK_TYPE_DIAL) || Blocked(a->approachX,a->approachY))return 0;
    stand_at(a);
    if(hoverKind!=1 || hoverIndex!=i)return 0;
    int initialGold=WalletRun(),initialLocks=locksOpened;
    const unsigned latchSeed=((unsigned)roomSeedUsed)^g_c256.runUidLo;
    CHECK(WristSelect(c,1,currentLevel,posX,posY,1,0,0,0,latchSeed)==0,"wrist uses actual nearby unopened wall chest");
    dirX=-dirX;dirY=-dirY;Update(.01f);
    CHECK(!(hoverKind==1 && hoverIndex==i),"looking away cannot select recessed chest");
    stand_at(a);
    CanityKeyDown(g_bindings[ACT_CANCEL_CHARGE],0);down();
    CHECK(Tact256EnvActive() && Tact256EnvCurrentKind()==ENV_WRENCH_PROBE_CRATE && !lockActive,"wrench+E opens probe, not puzzle");
    CanityKeyUp(g_bindings[ACT_CANCEL_CHARGE]);up();
    CHECK(!c->searched && WalletRun()==initialGold && !lockActive,"cancelled probe earns no contents");
    CanityKeyDown(g_bindings[ACT_CANCEL_CHARGE],0);down();
    for(int t=0;t<55;t++)Update(.01f);
    CHECK(!Tact256EnvActive() && !c->searched && WalletRun()==initialGold,"complete probe leaves ordinary chest intact");
    CanityKeyUp(g_bindings[ACT_CANCEL_CHARGE]);up();
    const int wasLocked=c->locked;
    if(wasLocked){
        down();
        CHECK(lockActive && c->locked,"E reaches real lock overlay");
        up();
        if(!lockActive)return 0;
        const int code=c->lockCode;
        CHECK(solve_dial(code) && !c->locked && locksOpened==initialLocks+1 &&
              WalletRun()>initialGold,"native dial hit testing unlocks and pays once");
        if(lockActive){CloseLockOverlay();return 0;}
        up();
    }
    stand_at(a);
    CHECK(hoverKind==1 && hoverIndex==i,"unlocked container remains the real search target");
    down();
    for(int t=0;t<200 && !c->searched;t++)Update(.01f);
    up();
    CHECK(c->searched,"E hold collects the actual generated recessed container");
    int money=WalletRun();
    CHECK(WristSelect(c,1,currentLevel,posX,posY,1,0,0,1,latchSeed)==-1,"searched recessed chest immediately drops from wrist rotation");
    pulse();
    CHECK(WalletRun()==money && c->searched,"completed chest does not repeat its payout");
    printf("container f%d slot%d axis%.0f actual lock=%d probe/search/wrist, object(%.2f %.2f)\n",currentLevel,i,a->yawDeg,wasLocked,a->x,a->y);
    return wasLocked?2:1;
}

static void save_layout(int marker,int floor,unsigned seed){
    CHECK(start_floor(marker,floor,seed),"run enters requested map generation");
    if(currentState!=STATE_PLAYING)return;
    static int savedMap[MAP_HEIGHT][MAP_WIDTH];
    static Container savedBoxes[MAX_CONTAINERS];
    static HideSpot savedHides[HIDESPOT_MAX];
    int hcount=hideSpotCount,ccount=containerCount;
    if(CanityMapGenUsesAlcoves(marker)){
        quiet_area();
        /* This test warps to the stand-off pose without the usual walking
           time. Let the existing post-lock/search hide cooldown elapse
           naturally before exercising the normal E entry. */
        up();
        for(int t=0;t<50 && hideBlockTimer>0;t++)Update(.01f);
        CHECK(hideBlockTimer<=0,"post-interaction hide cooldown elapsed through real frames");
        for(int i=0;i<hideSpotCount;i++){
            const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_HIDESPOT,i);
            if(a && a->recess && !hideSpots[i].broken && !Blocked(a->approachX,a->approachY)){
                stand_at(a);
                if(hideSpotNear==i && hoverKind==0){pulse();if(hiddenIn==i)break;}
            }
        }
        CHECK(hiddenIn>=0,"save new layout from inside a real alcove");
    }
    const int savedHidden=hiddenIn;
    float x=posX,y=posY;
    SpawnSmoke(x,y);UpdateSmokes(.20f);
    const SmokeCloud savedSmoke=smokes[0];
    CHECK(savedSmoke.active && savedSmoke.life>0 &&
          (!CanityRules256Active() || savedSmoke.life>SMOKE_LIFE),
          "isolated disk fixture includes a real early RC cloud or legacy cloud");
    memcpy(savedMap,worldMap,sizeof savedMap);
    memcpy(savedBoxes,containers,sizeof savedBoxes);
    memcpy(savedHides,hideSpots,sizeof savedHides);
    /* A cold in-process resume: discard live map and entity memory before
       re-reading the disk. No living save is used; runner isolates its dir. */
    SaveGame();
    CHECK(g_saveState==1,"isolated floor writes to disk");
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    memset(worldMap,1,sizeof worldMap);memset(containers,0,sizeof containers);memset(hideSpots,0,sizeof hideSpots);
    memset(smokes,0,sizeof smokes);
    containerCount=hideSpotCount=0;g_c256.mapGenVersion=-1;posX=posY=2.f;
    CHECK(LoadSettings() && SaveHasPendingRun(),"isolated disk profile finds pending run");
    ContinueRun();
    CHECK(currentState==STATE_PLAYING && g_c256.mapGenVersion==marker,"Continue restores old/new map marker");
    CHECK(!memcmp(savedMap,worldMap,sizeof savedMap),"Continue preserves actual map topology exactly");
    CHECK(ccount==containerCount && hcount==hideSpotCount,"Continue preserves entity count");
    for(int i=0;i<ccount && i<containerCount;i++)CHECK(same(savedBoxes[i].x,containers[i].x)&&same(savedBoxes[i].y,containers[i].y),"Continue preserves container coordinate");
    for(int i=0;i<hcount && i<hideSpotCount;i++)CHECK(same(savedHides[i].x,hideSpots[i].x)&&same(savedHides[i].y,hideSpots[i].y),"Continue preserves hide coordinate");
    CHECK(same(posX,x)&&same(posY,y),"Continue preserves valid player coordinate");
    CHECK(smokes[0].active && same(savedSmoke.life,smokes[0].life) &&
          same(savedSmoke.x,smokes[0].x) && same(savedSmoke.y,smokes[0].y),
          "Continue retains the correct remaining smoke lifetime, even above the old five seconds");
    CHECK(hiddenIn==savedHidden,"Continue preserves intended hidden state");
    if(CanityMapGenUsesAlcoves(marker)){
        int n=0;
        for(int i=0;i<SpatialAnchorCount();i++)if(SpatialAnchorAt(i)->recess)n++;
        CHECK(n>0,"Continue reconstructs real alcoves from saved coordinates and terrain");
        if(hiddenIn>=0){
            const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_HIDESPOT,hiddenIn);
            CHECK(a && a->recess,"hidden resumed slot retains its opening anchor");
            quiet_area();up();pulse();
            CHECK(hiddenIn==-1 && !Blocked(posX,posY),"E can exit resumed alcove");
        }
    }
    currentLevel=floor+1;Config256SetSeedOverride(1,seed+1);GenerateLevel();Config256SetSeedOverride(0,0);
    CHECK(g_c256.mapGenVersion==marker,"changing floor does not silently migrate map rules during existing run");
    printf("saved and cold restored marker=%d box=%d hide=%d\n",marker,ccount,hcount);
}

static void save_endless_noise(int marker){
    /* A real normal start isn't enough: the Endless run entry and floor
       generator must install the right global vs event-local multiplier. */
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    LoopQueueStart(START_ENDLESS,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    CHECK(currentState==STATE_PLAYING && isEndlessRun,"actual endless entry is playing");
    if(currentState!=STATE_PLAYING || !isEndlessRun)return;
    if(marker<CANITY_MAPGEN_256_DENSE)VerticalNewRun(0);
    CanitySetRuleVersion(CANITY_RULES_256_RC1);g_c256.mapGenVersion=marker;currentLevel=20;
    unsigned seed=1;
    for(;seed<10000;seed++){
        Sys256ResetRun(seed);Sys256EndlessBeginFloor(currentLevel);
        if(Sys256EndlessHasAnomaly(END_ANOM_METAL_ECHO) && !Sys256EndlessHasAnomaly(END_ANOM_MUTE_ZONE))break;
    }
    CHECK(seed<10000,"deterministic Metal Echo without Mute seed");
    if(seed>=10000)return;
    /* The run UID is the source used by ContinueRun to reconstruct anomalies. */
    g_c256.runUidLo=seed;
    unsigned words[4+END_BOON_COUNT]={0};words[0]=0x42554e31u;words[1]=2;
    words[4+END_BOON_SILENT_STEP]=1;
    CHECK(Sys256ImportBoons(words,currentLevel),"valid earlier Silent Step choice imported for isolated run");
    Config256SetSeedOverride(1,8541);GenerateLevel();Config256SetSeedOverride(0,0);
    float global=modNoiseMul,walk=Sys256EndlessFootstepMul(1),sprint=Sys256EndlessFootstepMul(0);
    CHECK(marker==CANITY_MAPGEN_256_DENSE?
          (same(global,1.f)&&same(walk,1.25f*.85f)&&same(sprint,1.25f)):
          (same(global,1.25f*.85f)&&same(walk,1.f)&&same(sprint,1.f)),
          "257 actual floor uses global multiplier once; 258 actual floor uses local step factor once");
    SaveGame();CHECK(g_saveState==1,"real endless floor with selected boon persists");
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    Sys256ResetRun(9999);g_c256.mapGenVersion=-1;modNoiseMul=.123f;
    CHECK(LoadSettings() && SaveHasPendingRun(),"endless snapshot read from isolated disk");
    ContinueRun();
    CHECK(currentState==STATE_PLAYING && isEndlessRun && currentLevel==20 && g_c256.mapGenVersion==marker,
          "cold Continue preserves saved endless generation and depth");
    CHECK(Sys256EndlessBoonRank(END_BOON_SILENT_STEP)==1 && Sys256EndlessHasAnomaly(END_ANOM_METAL_ECHO),
          "cold Continue restores saved boon and committed anomaly from run UID");
    CHECK(same(modNoiseMul,global)&&same(Sys256EndlessFootstepMul(1),walk)&&same(Sys256EndlessFootstepMul(0),sprint),
          "cold Continue retains correct legacy/global or expanded event-local acoustic formula");
    printf("endless disk marker=%d global=%.4f walk=%.4f sprint=%.4f\n",marker,global,walk,sprint);
}

static void future_refusal(void) {
    SaveGame();CHECK(g_saveState==1,"fixture writes current valid native save");
    CHECK(LoadSettings(),"native future fixture sources a valid pending blob");
    static SaveBlob future;
    future=*SaveTestBlob();future.v48.mapGenVersion=CANITY_MAPGEN_256_DENSE+1;
    unsigned char *payload=NULL;int n=SaveTestSerialize(&future,&payload);
    CHECK(n>0 && payload,"encode unknown map version for input rejection test");
    if(n<=0 || !payload)return;
    char file[MAX_PATH];
    SavePathForSlot(0,g_saveSlot,file,sizeof file);
    CHECK(SaveBackendWrite(file,payload,(size_t)n)==0,"write unknown version only in test directory");
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    CHECK(!LoadSettings() && g_saveError,"unknown future map version refused");
    SaveGame();
    unsigned char *got=malloc((size_t)n);
    if(got){
        CHECK(SaveBackendRead(file,got,(size_t)n)==n && !memcmp(got,payload,(size_t)n),
              "future save stays byte-identical after attempted save");
        free(got);
    }else CHECK(0,"future fixture readback allocated");
    free(payload);
}

int main(void){
    if(!getenv("CANITY_DATA_DIR") || !getenv("CANITY_DATA_DIR")[0] || g_hwnd)return 2;
    rng_world_seed(31);RunRngSeed(31);resIndex=2;winW=1280;winH=720;
    int hides=0,boxes=0,locked=0,saveFloor=2;unsigned saveSeed=8541;
    static const unsigned seeds[]={8541,48447,9474,49380,31,32,33,34,35,36,37,38,39};
    for(unsigned j=0;j<sizeof seeds/sizeof seeds[0] && !(hides&&boxes&&locked);j++)
    for(int floor=1;floor<=8 && !(hides&&boxes&&locked);floor++){
        if(!start_floor(CANITY_MAPGEN_256_ALCOVE,floor,seeds[j]))continue;
        quiet_area();
        for(int i=0;i<hideSpotCount && !hides;i++){
            const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_HIDESPOT,i);
            if(a && a->recess && hide_walk(a)){hides=1;saveFloor=floor;saveSeed=seeds[j];}
        }
        for(int i=0;i<containerCount && !(boxes&&locked);i++){
            const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_CONTAINER,i);
            if(a && a->recess){
                int result=chest_walk(a);
                if(result)boxes++;
                if(result==2)locked++;
            }
        }
    }
    CHECK(hides && boxes && locked,"generated alcoves include reachable cover, container, and a solved lock");
    save_layout(0,1,43);save_layout(CANITY_RULES_256_RC1,1,43);
    save_layout(CANITY_MAPGEN_256_ALCOVE,saveFloor,saveSeed);
    save_layout(CANITY_MAPGEN_256_DENSE,saveFloor,saveSeed);
    save_endless_noise(CANITY_MAPGEN_256_ALCOVE);
    save_endless_noise(CANITY_MAPGEN_256_DENSE);
    CHECK(cabinet_hunt(0,4),"base-threat real mouth hunt");
    CHECK(cabinet_hunt(2,3),"high-threat real mouth hunt");
    unlocked_clock();
    future_refusal();
    printf("Alcove interaction native: %d passed / %d failed\n",assertions-failures,failures);
    return failures?1:0;
}
