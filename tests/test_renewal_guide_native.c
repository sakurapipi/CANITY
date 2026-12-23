/* Runs actual tutorial rules against controlled actions; NOT an interactive course.
 * Run in a fresh CANITY_DATA_DIR containing renewal-guide-fixture, once per language.
 * The fixture validates 20 original prerequisites including graduation handoff.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common.h"
#include "tutorial.h"
#include "entity.h"
#include "state.h"
#include "loop_api.h"
#include "loop_private.h"
#include "player_api.h"
#include "world_api.h"
#include "save.h"
#include "lang.h"
#include "lockbox.h"
#include "wallet.h"
#include "render.h"
#include "sprites.h"
#include "hatch.h"
#include "present_api.h"

#define CHECK(x) do{if(!(x)){fprintf(stderr,"guide failed at %d step %d: %s\n",__LINE__,tutorialStep,#x);return 2;}}while(0)
void __wrap_PlatShowCursor(int visible){(void)visible;}
void __wrap_PlatSetCapture(int on){(void)on;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
int main(int argc,char **argv){
    CHECK(argc==2 && (!strcmp(argv[1],"en") || !strcmp(argv[1],"zh")));
    CHECK(getenv("CANITY_DATA_DIR") && strstr(getenv("CANITY_DATA_DIR"),"renewal-guide-fixture"));
    g_lang=!strcmp(argv[1],"en")?LANG_EN:LANG_ZH;
    InitPixels();SpritesInit();BuildShadeTables();
    LoopQueueStart(START_GUIDE,0);StartGame();
    CHECK(trainingMode && guideMode && TutorialStepTotal()==20 && TUT_DONE==20);
    CHECK(!tutorialDone && !TutorialRewardReady());
    int starting=WalletBank();
    for(int step=0;step<20;step++){
        CHECK(tutorialStep==step && TutorialStepNumber()==step+1 && !tutorialDone);
        char number[8];snprintf(number,sizeof(number),"%02d ",step+1);
        CHECK(!strncmp(TutorialObjective(),number,3) && TutorialHint()[0]);
        switch(step){
        case TUT_MOVE:posX=5.5f;posY=18.5f;break;
        case TUT_LOOK:dirX=0;dirY=-1;break;
        case TUT_SPRINT:sprinting=1;posX=10.5f;posY=18.5f;break;
        case TUT_LIGHT:flashlightOn=0;TutorialUpdate(.02f);CHECK(tutorialStep==step);flashlightOn=1;break;
        case TUT_MAP:isMapOpen=1;TutorialRecordMapOpened();TutorialUpdate(.02f);CHECK(tutorialStep==step);isMapOpen=0;break;
        case TUT_SEARCH:containers[0].searched=1;break;
        case TUT_CRANK:battery+=2;break;
        case TUT_SELECT:throwSelected=(throwSelected+1)%3;break;
        case TUT_THROW:TutorialRecordThrow();break;
        case TUT_BEACON:TutorialRecordAction(TUTOR_PHASE);break;
        case TUT_DECOY:TutorialRecordAction(TUTOR_DECOY);break;
        case TUT_KNOCK:TutorialRecordAction(TUTOR_WRENCH);break;
        case TUT_HIDE:hiddenIn=0;TutorialUpdate(.02f);CHECK(tutorialStep==step);hiddenIn=-1;break;
        case TUT_PULSE:TutorialRecordAction(TUTOR_PULSE);break;
        case TUT_LOCKS:containers[1].locked=0;break;
        case TUT_SHOP:TutorialRecordAction(TUTOR_SUPPLY);break;
        case TUT_UPGRADE:TutorialRecordAction(TUTOR_UPGRADE);break;
        case TUT_RHYTHM:TutorialRecordAction(TUTOR_RHYTHM);break;
        case TUT_BREAKER:breakerOpen=1;break;
        case TUT_EXIT:posX=exitX;posY=exitY;break;
        }
        TutorialUpdate(step==TUT_SPRINT?.40f:1.f/120.f);
        CHECK(tutorialStep==step+1);
    }
    CHECK(tutorialDone && TutorialRewardReady() && TutorialGraduationReward()==1);
    CHECK(WalletBank()==starting+1500);
    CHECK(SaveAwardTrainingGraduation()==2 && WalletBank()==starting+1500);
    printf("PASS %s controlled tutorial: 20 original prerequisites in order; graduation once, bank %d -> %d\n",argv[1],starting,WalletBank());
    return 0;
}
