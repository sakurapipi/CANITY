/* Native generator scenarios for the final round. Use a disposable profile
   and the same PlatFocused link wrapper as test_circuit258_seeds_native.c. */
#include "common.h"
#include "airlock.h"
#include "map_validator.h"
#include "core_rng.h"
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
    expect(VHDeck((int)exitX,(int)exitY)==(slot==8&&!AirHasAnnex()?2:0),"exit deck");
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
int main(int argc,char **argv){
    /* Optional exhaustive sweep, split deterministically across isolated profiles. */
    if(argc!=1 && argc!=3)return 2;
    unsigned part=argc==3?(unsigned)atoi(argv[1]):0;
    unsigned workers=argc==3?(unsigned)atoi(argv[2]):1;
    if(!workers || part>=workers || workers>100)return 2;
    unsigned total=0;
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
            unsigned samples=argc==3?(mode?100u:1000u):8u;
            for(unsigned k=1+part;k<=samples;k+=workers){
                scenario=k*2654435761u;
                Config256SetSeedOverride(1,scenario);
                air.span=slot==1||slot==2||slot==5?28:36;breakerOpen=0;
                if(mode){
                    srand(scenario);
                    rng_set_version(2);
                    rng_world_seed(scenario);
                }
                VerticalRestoreOnFloor((StorySave258){3,1,0,0},currentLevel);
                GenerateLevel();
                spaceChecks(count[(level-1)%8]);
                AirDoor d;MapCheck chk;
                expect(AirGetDoor(0,&d) && !Blocked(exitX,exitY),"clear departure");
                expect(!Blocked(d.x-.26f*d.nx,d.y-.26f*d.ny),"clear threshold");
                expect(worldMap[(int)(d.y+.06f*d.ny)][(int)(d.x+.06f*d.nx)],"wall");
                int ok=MapValidateRequiredRoute256(&chk);
                expect(ok,chk.firstError);
                if(level>1)expect(AirGetDoor(1,&d) && !Blocked(d.x-.51f*d.nx,d.y-.51f*d.ny),"arrival");
                total++;
            }
        }
    }
    printf("Vertical 258 PASS %u maps\n",total);
    return 0;
}
