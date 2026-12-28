/* Native generator scenarios for the final round. Use a disposable profile
   and the same PlatFocused link wrapper as test_circuit258_seeds_native.c. */
#include "common.h"
#include "airlock.h"
#include "vertical258.h"
#include "config_256.h"
#include "loop_api.h"
#include "loop_private.h"
#include "state.h"
#include "world_api.h"
#include "player_api.h"
#include "present_api.h"
#include "save.h"
#include "room_theme.h"
#include "environment_256.h"
#include <stdio.h>
#include <stdlib.h>

int __wrap_PlatFocused(void){return 1;}
static unsigned scenario;
static void expect(int ok,const char *why){
    if(!ok){
        fprintf(stderr,"Sector %d seed %u failed: %s\n",currentLevel,scenario,why);
        exit(1);
    }
}
static void spaceChecks(int n){
    StorySave258 save=VerticalCapture(1,posX,posY);
    expect(save.stories==(unsigned)n && save.generation==3,"space generation");
    expect(VerticalSaveValid(save,currentLevel,posX,posY,&worldMap[0][0]),"space round trip");
    StorySave258 bad=save;bad.stories=4;
    expect(!VerticalSaveValid(bad,currentLevel,posX,posY,&worldMap[0][0]),"reject invented deck");
    if(n<2)return;
    expect(VerticalConnected(),"routes after removal of each stair");
    expect(roomTheme.active,"gallery device");
    int slot=VHSlot(currentLevel);
    expect(VHDeck((int)exitX,(int)exitY)==(slot==8?2:0),"exit deck");
    expect(VHDeck((int)breaker.x,(int)breaker.y)==(slot==8?1:0),"breaker deck");
    if(slot==6){
        expect(CircuitIndependent() && grid257.count==3,"independent lines");
        for(int i=0;i<3;i++)
            expect(VHDeck((int)grid257.panel[i].x,(int)grid257.panel[i].y)==i,"one line per floor");
    }
    if(slot==8){
        expect(Env256IsFinalContainmentFloor(currentLevel)==!isEndlessRun,"no endless finale");
        int count=0;
        for(int i=0;i<containerCount;i++)if(containers[i].active && containers[i].content==1 &&
            VHDeck((int)containers[i].x,(int)containers[i].y)<2)count++;
        expect(count>=fusesNeeded,"ascending route without a 3F fuse");
    }
    float x=n==3?17.5f:21.5f,y=n==3?4.5f:13.5f;
    save=VerticalCapture(1,x,y);
    expect(save.stair && VerticalSaveValid(save,currentLevel,x,y,&worldMap[0][0]),"save on stair");
    save.height+=.1f;
    expect(!VerticalSaveValid(save,currentLevel,x,y,&worldMap[0][0]),"reject wrong stair elevation");
}
int main(void){
    static const int count[]={1,1,2,2,1,3,2,3};
    LoadSettings();CanitySetRuleVersion(CANITY_RULES_256_RC1);
    ResetRunModeFlags();currentState=STATE_MAIN_MENU;runInProgress=0;
    Config256SetSeedOverride(1,183);
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    for(int mode=0;mode<2;mode++){
        isEndlessRun=mode;
        for(int level=1;level<=(mode?16:8);level++){
            currentLevel=level;
            int slot=VHSlot(level);
            for(unsigned k=1;k<=8;k++){
                scenario=k*2654435761u;
                Config256SetSeedOverride(1,scenario);
                air.span=slot==1||slot==2||slot==5?28:36;breakerOpen=0;
                GenerateLevel();
                spaceChecks(count[(level-1)%8]);
            }
        }
    }
    puts("Vertical 258 PASS");
    return 0;
}
