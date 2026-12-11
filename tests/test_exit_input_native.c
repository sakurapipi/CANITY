#include "game.h"
#include "state.h"
#include "loop_api.h"
#include "loop_private.h"
#include "present_api.h"
#include "player_api.h"
#include "run_rewards.h"
#include "plat.h"
#include "wallet.h"
#include "ui.h"
#include "tactical_tools.h"
#include "control_effect.h"
#include <stdio.h>
#include <string.h>
/* Include the Windows adapter so the fixture can replace only its XInput provider. */
#ifdef EXIT_TEST_GAMEPAD_SOURCE
#include EXIT_TEST_GAMEPAD_SOURCE
#else
#include "../src/gamepad.c"
#endif
#include "run_stats.h"
static XGSTATE sample;
static int physical[256],focus=1,checks,failed;
static DWORD WINAPI fakePad(DWORD index, XGSTATE *st){(void)index;*st=sample;return 0;}
int __wrap_PlatFocused(void){return focus;}
int __wrap_PlatMinimized(void){return 0;}
int __wrap_PlatKeyDown(int vk){return (unsigned)vk<256u?physical[vk]:0;}
void __wrap_PlatShowCursor(int visible){(void)visible;}
#define C(e) do{checks++;if(!(e)){failed++;fprintf(stderr,"FAIL %d: %s\n",__LINE__,#e);}}while(0)
static void start(void){
 LoopQueueStart(START_NORMAL,0);StartGame();if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
 memset(physical,0,sizeof physical);memset(&sample,0,sizeof sample);LoopClearInputEdges();GamepadPoll();
 RunExitChoiceOpen();exitChoiceT=.25f;
}
static void kDown(int vk){physical[vk]=1;WindowProc(NULL,WM_KEYDOWN,vk,0);}
static void kUp(int vk){physical[vk]=0;WindowProc(NULL,WM_KEYUP,vk,0);}
static void frame(void){PollInput();Update(.01f);}
static void test_single_press_solvent(void) {
 focus=1;start();exitChoiceOpen=exitChoiceConfirm=0;currentState=STATE_PLAYING;
 g_bindings[ACT_THROW]=VK_RBUTTON;throwSelected=TOOL_FIRST_ITEM+TOOL_SOLVENT;
 tactical.inventory[TOOL_SOLVENT]=4; ControlReset();frame();
 C(ControlBeginTimed(CTRL_SPIDER_WEB,5.0f,.5f,1.0f));
 physical[VK_RBUTTON]=1;frame();
 C(tactical.inventory[TOOL_SOLVENT]==3 && !isCharging);
 for(int i=0;i<8;i++)frame();
 C(tactical.inventory[TOOL_SOLVENT]==3);
 physical[VK_RBUTTON]=0;frame();
 C(tactical.inventory[TOOL_SOLVENT]==3 && !isCharging);
 physical[VK_RBUTTON]=1;frame();
 C(tactical.inventory[TOOL_SOLVENT]==2);
 physical[VK_RBUTTON]=0;frame();ControlReset();
}

int main(void){
 pGetState=fakePad;start();
 C(exitChoiceOpen && exitChoiceSelection==0);
 kDown(VK_DOWN);C(exitChoiceSelection==1);
 frame();C(exitChoiceSelection==1);
 printf("DOWN after entire frame: selection=%d\n",exitChoiceSelection);
 kUp(VK_DOWN);frame();
 start();kDown(VK_RIGHT);frame();C(exitChoiceSelection==1);kUp(VK_RIGHT);frame();
 start();
 sample.Gamepad.wButtons=0x2;frame();C(exitChoiceSelection==1);
 frame();C(exitChoiceSelection==1);
 sample.Gamepad.wButtons=0;frame();
 sample.Gamepad.wButtons=0x1000;frame();C(exitChoiceOpen && exitChoiceConfirm && runInProgress);
 for(int i=0;i<40;i++)frame();
 C(exitChoiceOpen && exitChoiceConfirm && runInProgress);
 sample.Gamepad.wButtons=0;frame();sample.Gamepad.wButtons=0x2000;frame();
 C(exitChoiceOpen && !exitChoiceConfirm && runInProgress);
 start();sample.Gamepad.wButtons=8;frame();C(exitChoiceSelection==1);
 sample.Gamepad.wButtons=0;frame();sample.Gamepad.wButtons=4;frame();C(exitChoiceSelection==0);
 sample.Gamepad.wButtons=0;frame();sample.Gamepad.wButtons=10;frame();C(exitChoiceSelection==1);
 start();g_bindings[ACT_MENU_DOWN]='I';
 kDown(VK_DOWN);frame();C(exitChoiceSelection==1);kUp(VK_DOWN);frame();
 kDown('I');frame();C(exitChoiceSelection==0);kUp('I');frame();
 kDown('I');frame();C(exitChoiceSelection==1);kUp('I');frame();
 kDown(VK_RETURN);frame();C(exitChoiceConfirm);kUp(VK_RETURN);frame();
 exitChoiceT=.25f;kDown(VK_ESCAPE);frame();C(exitChoiceOpen&&!exitChoiceConfirm);kUp(VK_ESCAPE);frame();
 g_bindings[ACT_MENU_DOWN]=VK_DOWN;
 start();sample.Gamepad.wButtons=8;frame();sample.Gamepad.wButtons=0;frame();
 sample.Gamepad.wButtons=0x1000;frame();C(exitChoiceConfirm&&runInProgress);
 sample.Gamepad.wButtons=0;frame();exitChoiceT=.60f;
 sample.Gamepad.wButtons=8;frame();C(exitChoiceSelection==1);
 sample.Gamepad.wButtons=0;frame();
 int captures=dailyEscapeCount;sample.Gamepad.wButtons=0x1000;frame();
 C(currentState==STATE_GAMEOVER&&!exitChoiceOpen&&!runInProgress&&dailyEscapeCount==captures+1);
 for(int j=0;j<20;j++)frame();
 C(dailyEscapeCount==captures+1);
 printf("D-Pad RIGHT after entire frame: selection=%d\n",exitChoiceSelection);
 start();kDown('2');C(exitChoiceConfirm && exitChoiceOpen);
 int oldBank=bankGold; focus=0;frame();
 printf("After focus loss: state=%d paused=%d open=%d confirm=%d run=%d bank=%d prior=%d\n",currentState,STATE_PAUSED,exitChoiceOpen,exitChoiceConfirm,runInProgress,bankGold,oldBank);
 C(currentState==STATE_PAUSED && !exitChoiceOpen && runInProgress && bankGold==oldBank);
 /* Buttons occupy the same row across prompts. A rapid second click
    must not extract; a click on Back must cancel immediately. */
 focus=1;start();
 RECT click; ExitChoiceButtonRect(1,&click);
 int mx=(click.left+click.right)/2,my=(click.top+click.bottom)/2;
 CanityMouseClick(mx,my);
 C(exitChoiceConfirm && runInProgress);
 exitChoiceT=.24f; CanityMouseClick(mx,my);
 C(exitChoiceOpen && exitChoiceConfirm && runInProgress);
 ExitChoiceButtonRect(0,&click);
 CanityMouseClick((click.left+click.right)/2,(click.top+click.bottom)/2);
 C(exitChoiceOpen && !exitChoiceConfirm && runInProgress);
 test_single_press_solvent();
 printf("Wrapper-focused exit checks: %d/%d pass\n",checks-failed,checks);
 return failed?1:0;
}
