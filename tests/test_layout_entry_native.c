/* Real accepted entry, mode boundaries and disk Continue after the
 * map-generation policy moves out of the independently linked rules. */
#include "game.h"
#include "loop_api.h"
#include "loop_private.h"
#include "config_256.h"
#include "save.h"
#include "state.h"
#include "protocol.h"
#include "world_api.h"
#include "environment_256.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails=0,checks=0;
#define CHECK(v,s) do{checks++;if(!(v)){fails++;fprintf(stderr,"FAIL %s at %d\n",s,__LINE__);}}while(0)

static void Entry(int mode,int stage){
    LoopQueueStart(mode,stage);
    StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
}

static void ResumeMarker(int expected){
    static int map[MAP_HEIGHT][MAP_WIDTH];
    static HideSpot hides[HIDESPOT_MAX];
    static Container boxes[MAX_CONTAINERS];
    static EnvWorldObject fixtures[ENV_WORLD_OBJ_MAX];
    int fixtureCount=Env256WorldObjectCount();
    for(int k=0;k<fixtureCount;k++)fixtures[k]=*Env256WorldObjectAt(k);
    memcpy(map,worldMap,sizeof map);
    memcpy(hides,hideSpots,sizeof hides);
    memcpy(boxes,containers,sizeof boxes);
    SaveGame();
    CHECK(g_saveState==1 && !g_saveError,"actual save succeeds");
    CHECK(LoadSettings()&&SaveHasPendingRun(),"actual disk load returns pending run");
    ContinueRun();
    CHECK(g_c256.mapGenVersion==expected,"disk Continue restores exact generation marker");
    CHECK(!memcmp(map,worldMap,sizeof map),"disk Continue preserves map cells");
    for(int k=0;k<HIDESPOT_MAX;k++)
        CHECK(hides[k].active==hideSpots[k].active && hides[k].x==hideSpots[k].x && hides[k].y==hideSpots[k].y,
              "disk Continue preserves hide coordinates");
    for(int k=0;k<containerCount;k++)
        CHECK(boxes[k].active==containers[k].active && boxes[k].x==containers[k].x && boxes[k].y==containers[k].y,
              "disk Continue preserves container coordinates");
    if(expected==CANITY_MAPGEN_256_DENSE){
        CHECK(fixtureCount==Env256WorldObjectCount(),"dense Continue restores exact fixture set");
        for(int k=0;k<fixtureCount&&k<Env256WorldObjectCount();k++){
            const EnvWorldObject* o=Env256WorldObjectAt(k);
            CHECK(fixtures[k].kind==o->kind && fixtures[k].active==o->active &&
                  Dist2(fixtures[k].x,fixtures[k].y,o->x,o->y)<.000121f &&
                  fixtures[k].dirX==o->dirX && fixtures[k].dirY==o->dirY,
                  "dense Continue restores saved fixture slot, point and orientation");
        }
    }
}

int main(void){
    if(!getenv("CANITY_DATA_DIR")||!getenv("CANITY_DATA_DIR")[0]||g_hwnd)return 2;
    Entry(START_NORMAL,0);
    CHECK(!dailyMode&&!campaignMode&&!trainingMode&&!protocolRun.story&&!isEndlessRun &&
          g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE,
          "actual normal menu entry enables new map generation");
    ResumeMarker(CANITY_MAPGEN_256_DENSE);
    Entry(START_ENDLESS,0);
    CHECK(isEndlessRun&&g_c256.mapGenVersion==CANITY_MAPGEN_256_DENSE,
          "actual endless entry enables new map generation");
    ResumeMarker(CANITY_MAPGEN_256_DENSE);
    /* A separately generated historical layout, not current topology with
       a mismatched marker. Continue binds the run to old generation. */
    Entry(START_NORMAL,0);
    g_c256.mapGenVersion=CANITY_MAPGEN_256_ALCOVE;
    GenerateLevel();
    ResumeMarker(CANITY_MAPGEN_256_ALCOVE);
    currentLevel++;GenerateLevel();
    CHECK(g_c256.mapGenVersion==CANITY_MAPGEN_256_ALCOVE,"continued 257 run retains historical layout");
    Entry(START_NORMAL,0);
    g_c256.mapGenVersion=CANITY_RULES_256_RC1;
    GenerateLevel();
    ResumeMarker(CANITY_RULES_256_RC1);
    currentLevel++;GenerateLevel();
    CHECK(g_c256.mapGenVersion==CANITY_RULES_256_RC1,"continued old run keeps layout marker after next floor");
    Entry(START_DAILY,0);
    CHECK(dailyMode&&!CanityMapGenUsesAlcoves(g_c256.mapGenVersion),"daily seed/layout policy remains unchanged");
    Entry(START_CAMPAIGN,0);
    CHECK(campaignMode&&!CanityMapGenUsesAlcoves(g_c256.mapGenVersion),"campaign layout policy remains unchanged");
    Entry(START_TRAINING,0);
    CHECK(trainingMode&&!CanityMapGenUsesAlcoves(g_c256.mapGenVersion),"training layout policy remains unchanged");
    Entry(START_GUIDE,0);
    CHECK(trainingMode&&!CanityMapGenUsesAlcoves(g_c256.mapGenVersion),"guided training layout policy remains unchanged");
    Entry(START_STORY,1);
    CHECK(!protocolRun.story && currentState==STATE_MAIN_MENU && !ProtocolCinematicActive(),"retired story cannot launch");
    printf("Layout entry native: %d checks, %d failed\n",checks,fails);
    return fails?1:0;
}
