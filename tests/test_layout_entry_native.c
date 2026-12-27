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
}

int main(void){
    if(!getenv("CANITY_DATA_DIR")||!getenv("CANITY_DATA_DIR")[0]||g_hwnd)return 2;
    Entry(START_NORMAL,0);
    CHECK(!dailyMode&&!campaignMode&&!trainingMode&&!protocolRun.story&&!isEndlessRun &&
          g_c256.mapGenVersion==CANITY_MAPGEN_256_ALCOVE,
          "actual normal menu entry enables new map generation");
    ResumeMarker(CANITY_MAPGEN_256_ALCOVE);
    Entry(START_ENDLESS,0);
    CHECK(isEndlessRun&&g_c256.mapGenVersion==CANITY_MAPGEN_256_ALCOVE,
          "actual endless entry enables new map generation");
    ResumeMarker(CANITY_MAPGEN_256_ALCOVE);
    /* A separately generated historical layout, not current topology with
       a mismatched marker. Continue binds the run to old generation. */
    Entry(START_NORMAL,0);
    g_c256.mapGenVersion=CANITY_RULES_256_RC1;
    GenerateLevel();
    ResumeMarker(CANITY_RULES_256_RC1);
    currentLevel++;GenerateLevel();
    CHECK(g_c256.mapGenVersion==CANITY_RULES_256_RC1,"continued old run keeps layout marker after next floor");
    Entry(START_DAILY,0);
    CHECK(dailyMode&&g_c256.mapGenVersion!=CANITY_MAPGEN_256_ALCOVE,"daily seed/layout policy remains unchanged");
    Entry(START_CAMPAIGN,0);
    CHECK(campaignMode&&g_c256.mapGenVersion!=CANITY_MAPGEN_256_ALCOVE,"campaign layout policy remains unchanged");
    Entry(START_TRAINING,0);
    CHECK(trainingMode&&g_c256.mapGenVersion!=CANITY_MAPGEN_256_ALCOVE,"training layout policy remains unchanged");
    Entry(START_GUIDE,0);
    CHECK(trainingMode&&g_c256.mapGenVersion!=CANITY_MAPGEN_256_ALCOVE,"guided training layout policy remains unchanged");
    Entry(START_STORY,1);
    CHECK(protocolRun.story&&g_c256.mapGenVersion!=CANITY_MAPGEN_256_ALCOVE,"story layout policy remains unchanged");
    printf("Layout entry native: %d checks, %d failed\n",checks,fails);
    return fails?1:0;
}
