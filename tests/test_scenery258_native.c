/* Isolated off-screen fixture: actual generation, collision, interaction,
   two separate E holds, save/continue, and authored lock preservation. */
#include "game.h"
#include "spatial_anchor.h"
#include "environment_256.h"
#include "config_256.h"
#include "entity.h"
#include "room_theme.h"
#include "core_rng.h"
#include "state.h"
#include "player_api.h"
#include "world_api.h"
#include "loop_api.h"
#include "loop_private.h"
#include "present_api.h"
#include "save.h"
#include "render.h"
#include "wallet.h"
#include "hatch.h"
#include "event_runtime.h"
#include <stdio.h>
#include <stdlib.h>
void __wrap_PlatShowCursor(int yes){(void)yes;}
void __wrap_PlatSetCapture(int yes){(void)yes;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
int __wrap_PlatFocused(void){return 1;}
static int count,errors;
#define CHECK(X) do{++count;if(!(X)){fprintf(stderr,"FAIL %d %s level=%d\n",__LINE__,#X,currentLevel);errors++;}}while(0)
static void ticks(int down,int n){
    keys[g_bindings[ACT_INTERACT]]=down;
    for(int i=0;i<n;i++)Update(.02f);
}
static int try_box(int i,const SpatialAnchor *a){
    if(!a || !a->recess || Blocked(a->approachX,a->approachY))return 0;
    posX=a->approachX;posY=a->approachY;
    float d=hypotf(a->x-posX,a->y-posY);if(d<.01f)return 0;
    dirX=(a->x-posX)/d;dirY=(a->y-posY)/d;ApplyFov();
    for(int j=0;j<MON_HUNTER_MAX;j++)monHunters[j].active=0;
    for(int j=0;j<LIGHTBEAST_MAX;j++)lightBeasts[j].active=0;
    ticks(0,4);if(hoverKind!=1||hoverIndex!=i)return 0;
    int before=WalletRun(),stats=runSearched;
    ticks(1,175);
    CHECK(containers[i].lockCode==CABINET_TOP_SEARCHED && !containers[i].searched);
    CHECK(WalletRun()==before+3 && runSearched==stats);
    ticks(0,30);
    SaveGame();CHECK(g_saveState==1);ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    CHECK(LoadSettings());ContinueRun();ticks(0,6);
    CHECK(containers[i].lockCode==CABINET_TOP_SEARCHED && !containers[i].searched);
    CHECK(WalletRun()==before+3);
    ticks(1,140);CHECK(containers[i].searched==1 && runSearched==stats+1);
    ticks(0,10);int settled=WalletRun();
    SaveGame();CHECK(g_saveState==1);ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    CHECK(LoadSettings());ContinueRun();ticks(0,4);
    CHECK(containers[i].searched && WalletRun()==settled);
    ticks(1,130);CHECK(WalletRun()==settled && containers[i].searched);ticks(0,4);
    return 1;
}
static void cross_floor_continue(void){
    unsigned src=8064,dst=8065;
    for(unsigned t=0;t<16;t++,dst++){
        unsigned char pockets[MAP_HEIGHT][MAP_WIDTH]={{0}};
        currentLevel=2;Config256SetSeedOverride(1,dst);GenerateLevel();
        for(int j=0;j<SpatialAnchorCount();j++){
            const SpatialAnchor *a=SpatialAnchorAt(j);
            if(a->recess)pockets[a->cellY][a->cellX]=1;
        }
        currentLevel=2;Config256SetSeedOverride(1,src);GenerateLevel();
        for(int y=2;y<MAP_HEIGHT-2;y++)for(int x=2;x<MAP_WIDTH-2;x++){
            float px=x+.43f,py=y+.55f;
            if(!pockets[y][x]||Blocked(px,py)||worldMap[y][x])continue;
            posX=px;posY=py;hiddenIn=-1;playerInSafe=0;SaveGame();CHECK(g_saveState==1);
            Config256SetSeedOverride(1,dst);GenerateLevel();
            CHECK(Blocked(px,py));Config256SetSeedOverride(0,0);
            currentState=STATE_MAIN_MENU;runInProgress=0;CHECK(LoadSettings());ContinueRun();
            CHECK(!Blocked(px,py) && fabsf(posX-px)<.005f && fabsf(posY-py)<.005f);return;
        }
    }
    CHECK(0 && "find the same cell free on source and blocked on destination");
}
int main(void){
    if(!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    CHECK(currentState==STATE_PLAYING);
    int eventInVault=0,bank=0,sockets=0,dual=0,tested=0,filled=0,approaches=0;
    for(unsigned n=0;n<84;n++){
        currentLevel=1+(int)(n%7);Config256SetSeedOverride(1,8039+n);GenerateLevel();Config256SetSeedOverride(0,0);
        for(int j=0;j<SpatialAnchorCount();j++){
            const SpatialAnchor *a=SpatialAnchorAt(j);
            if(!a->recess)continue;
            CHECK(Blocked(a->x,a->y));filled++;
            if(!Blocked(a->approachX,a->approachY) && HasLOS(a->approachX,a->approachY,a->x,a->y))approaches++;
        }
        int candidate=-1;
        for(int i=0;i<containerCount;i++){
            const SpatialAnchor *a=SpatialAnchorFind(ANCHOR_CONTAINER,i);
            if(!containers[i].active||!a)continue;
            if(EventCacheOwns(&containers[i]) && roomTheme.active && roomTheme.theme==HATCH_STORAGE){
                eventInVault++;CHECK(!RoomThemeVaultChest(i));
                CHECK(RoomThemeVaultReward(i)<0);
            }
            if(containers[i].content==11 && RoomThemeVaultChest(i)){
                bank++;sockets+=a->flushVault;
                if(!a->flushVault)fprintf(stderr,"unseated bank safe seed=%u slot=%d at=(%.3f,%.3f) landmark=(%.2f,%.2f) active=%d\n",
                    8039+n,i,a->x,a->y,roomTheme.landmarkX,roomTheme.landmarkY,roomTheme.active);
                CHECK(a->flushVault);
                if(a->flushVault)CHECK(Blocked(a->x,a->y) && !Blocked(a->approachX,a->approachY) &&
                    HasLOS(a->approachX,a->approachY,a->x,a->y));
            }
            if(SpatialCabinetTiers(&containers[i])){
                dual++;if(a->recess)candidate=i;
                CHECK(!containers[i].locked && !containers[i].mimicHost && containers[i].content!=1);
            }
        }
        if(candidate>=0&&!tested)tested=try_box(candidate,SpatialAnchorFind(ANCHOR_CONTAINER,candidate));
    }
    cross_floor_continue();
    /* Historical alcove layout retains its original single-tray save. */
    currentLevel=2;g_c256.mapGenVersion=CANITY_MAPGEN_256_ALCOVE;
    Config256SetSeedOverride(1,8039);GenerateLevel();Config256SetSeedOverride(0,0);
    for(int i=0;i<containerCount;i++)CHECK(!SpatialCabinetTiers(&containers[i]));
    SaveGame();CHECK(g_saveState==1);
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;CHECK(LoadSettings());ContinueRun();
    CHECK(g_c256.mapGenVersion==CANITY_MAPGEN_256_ALCOVE);
    for(int i=0;i<containerCount;i++)CHECK(!SpatialCabinetTiers(&containers[i]));
    CHECK(eventInVault>0);
    CHECK(bank>0&&sockets==bank&&dual>0&&tested&&filled>0&&approaches>0);
    printf("scenery258 checks=%d errors=%d rooms=84 vault=%d/%d cabinet=%d recess=%d approaches=%d actual_two_hold_and_continue=%d\n",
           count,errors,sockets,bank,dual,filled,approaches,tested);return !!errors;
}
