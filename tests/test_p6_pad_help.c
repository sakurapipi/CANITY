/* Run with the production objects except src_gamepad.c.o, a fresh profile,
 * and link wrappers for PlatFocused, PlatShowCursor and PlatKeyDown. */
#include "../src/gamepad.c"
#include "game.h"
#include "shop.h"
#include "state.h"
#include "tutorial.h"
#include "hints.h"
#include "loop_private.h"
#include "tactical_tools.h"
#include "lang.h"
#include <stdio.h>
static int checks,fail;
#define CHECK(expr) do {++checks;if(!(expr)){fprintf(stderr,"FAIL %d %s\n",__LINE__,#expr);++fail;}}while(0)
static XGSTATE sample;
static DWORD WINAPI ReadSample(DWORD index,XGSTATE *out){
    (void)index;*out=sample;return 0;
}
int __wrap_PlatFocused(void){return 1;}
int __wrap_PlatKeyDown(int k){(void)k;return 0;}
void __wrap_PlatShowCursor(int value){(void)value;}
static void pad(unsigned buttons){sample.Gamepad.wButtons=(WORD)buttons;GamepadPoll();}
static void backpack(int key){
    g_bindings[ACT_BACKPACK]=key;
    pad(0);pad(0x20);
    CHECK(TacticalPanelOpen());
    pad(0x20);CHECK(TacticalPanelOpen());
    pad(0);pad(0x20);CHECK(!TacticalPanelOpen());
    if(TacticalPanelOpen())TacticalInputKey(VK_ESCAPE,0);
    pad(0);
}
int main(void){
    if(!getenv("CANITY_DATA_DIR")||g_hwnd)return 2;
    pGetState=ReadSample;
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    CHECK(currentState==STATE_PLAYING && AirP6External());
    pad(0);backpack('B');backpack('Y');backpack('J');backpack(0);
    air.phase=AIR_SEAL;pad(0x20);CHECK(!TacticalPanelOpen());pad(0);
    air.phase=AIR_READY;backpack(0);air.phase=AIR_OUT;
    sample.Gamepad.sThumbLY=32000;pad(0);
    CHECK(GamepadActionDown(ACT_MOVE_FWD));
    CHECK(!GamepadActionDown(ACT_ARM_DECOY));
    sample.Gamepad.sThumbLY=-32000;pad(0);
    CHECK(GamepadActionDown(ACT_MOVE_BACK));
    CHECK(!GamepadActionDown(ACT_ROOM_DETAILS));
    sample.Gamepad.sThumbLY=0;pad(0);
    hiddenIn=0;
    CHECK(!ShopUsesCover());
    CanityKeyDown(g_bindings[ACT_UPGRADE],0);CanityKeyUp(g_bindings[ACT_UPGRADE]);
    CHECK(currentState==STATE_PLAYING);
    CHECK(!pickupMsg || (!strstr(pickupMsg,"hide")&&!strstr(pickupMsg,"藏身")));
    hiddenIn=-1;
    LoopQueueStart(START_GUIDE,0);StartGame();
    CHECK(guideMode && trainingMode);
    g_bindings[ACT_ARM_DECOY]='4';g_lang=LANG_EN;
    tutorialStep=TUT_DECOY;
    CHECK(strstr(TutorialHint(),"4")!=NULL);
    g_bindings[ACT_UPGRADE]=VK_F3;g_bindings[ACT_ARM_DECOY]=VK_F2;
    for(int lang=0;lang<2;lang++){
        g_lang=lang?LANG_ZH:LANG_EN;tutorialStep=TUT_DECOY;
        CHECK(strstr(TutorialHint(),"F2")!=NULL);
        for(int i=TUT_SHOP;i<=TUT_RHYTHM;i++){
            tutorialStep=i;CHECK(strstr(TutorialHint(),"F3")!=NULL);
        }
        HintCoverRequired();CHECK(pickupMsg && strstr(pickupMsg,"F3"));
    }
    hiddenIn=0;CHECK(ShopUsesCover() && ShopCanOpen());
    CanityKeyDown(VK_F3,0);CanityKeyUp(VK_F3);
    CHECK(currentState==STATE_SAFEHOUSE);
    printf("Preview 6 pad, cover and tutorial: %d checks, %d failures\n",checks,fail);
    return fail?1:0;
}
