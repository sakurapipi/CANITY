#include "game.h"
#include "state.h"
#include "desktop_pacing.h"
#include "render.h"
#include "loop_api.h"
#include "loop_private.h"
#include "player_api.h"
#include "world_api.h"
#include "plat.h"
#include <string.h>
#include "present_api.h"
#include "protocol.h"
#include "ui.h"
#include "save.h"
#include "wallet.h"
#include <stdio.h>
/* Production Win32 interaction dispatch with controlled physical input. */
#include "../src/gamepad.c"

static XGSTATE sample;
static int checks,failures,physical[256];
static DWORD WINAPI FakePad(DWORD index,XGSTATE *state) {
    (void)index;
    *state=sample;
    return 0;
}
int __wrap_PlatFocused(void){return 1;}
int __wrap_PlatMinimized(void){return 0;}
int __wrap_PlatKeyDown(int vk){return (unsigned)vk<256u?physical[vk]:0;}
void __wrap_PlatShowCursor(int visible){(void)visible;}
#define CHECK(e) do { checks++; if(!(e)){failures++;fprintf(stderr,"FAIL %d: %s\n",__LINE__,#e);} } while(0)
static void Button(WORD value) {sample.Gamepad.wButtons=value;GamepadPoll();}
static void PressA(void) {Button(0);Button(0x1000);}

static void TestPointerAndChapterHandoff(void) {
    Button(0);
    memset(physical,0,sizeof physical);
    resetInputState=0;currentState=STATE_PLAYING;
    g_bindings[ACT_CANCEL_CHARGE]=VK_LBUTTON;
    g_bindings[ACT_FLASHLIGHT]='F';
    g_bindings[ACT_THROW]=VK_RBUTTON;
    g_bindings[ACT_MOVE_FWD]='W';

    ProtocolBegin(1,0);
    currentLevel=1;runInProgress=1;gameWon=0;GenerateLevel();
    flares=2;throwSelected=0;throwCd=0;
    CHECK(protocolRun.story==1 && ProtocolPeacefulStory());
    isCharging=1;mouseCharge=.4f;holdingNow=1;holdTimer=.5f;cranking=1;crankTimer=.4f;
    keyPressed['W']=1;
    ProtocolCinematicStart();
    CHECK(!isCharging && !mouseCharge && !holdingNow && !holdTimer && !cranking && !crankTimer);
    CHECK(!keyPressed['W']);
    physical[VK_LBUTTON]=1;
    WindowProc(NULL,WM_LBUTTONDOWN,MK_LBUTTON,0);
    CHECK(!ProtocolCinematicActive());
    PollInput();
    CHECK(!ActionIsDown(ACT_CANCEL_CHARGE) && !IsActionPressed(ACT_CANCEL_CHARGE));
    physical[VK_LBUTTON]=0;
    WindowProc(NULL,WM_LBUTTONUP,0,0);
    physical[VK_LBUTTON]=1;
    PollInput(); /* A release and fresh press can land within one poll interval. */
    CHECK(ActionIsDown(ACT_CANCEL_CHARGE) && IsActionPressed(ACT_CANCEL_CHARGE));
    Update(.01f);
    CHECK(wrenchCharge>0.f);
    physical[VK_LBUTTON]=0;
    WindowProc(NULL,WM_LBUTTONUP,0,0);
    ClearKeyEdges();

    /* Test the real chapter exit handoff, with the preceding objectives set. */
    protocolRun.flags|=1u|4u|PROTOCOL_MISSION_SOLVED;
    breakerOpen=1;posX=exitX;posY=exitY;
    CHECK(ProtocolExitReady());
    Update(.01f);
    CHECK(protocolRun.story==2 && currentLevel==2 && ProtocolCinematicActive() &&
          currentState==STATE_PLAYING && SaveHasPendingRun());
    physical['W']=physical[VK_RBUTTON]=1;
    PollInput();
    ProtocolCinematicTick(8.05f);
    CHECK(!ProtocolCinematicActive());
    PollInput();
    CanityKeyDown('W',1);
    CHECK(!ActionIsDown(ACT_MOVE_FWD) && !IsActionPressed(ACT_MOVE_FWD));
    CHECK(!ActionIsDown(ACT_THROW) && !IsActionPressed(ACT_THROW) && !isCharging);
    physical['W']=0;CanityKeyUp('W');
    physical[VK_RBUTTON]=0;WindowProc(NULL,WM_RBUTTONUP,0,0);
    physical['W']=physical[VK_RBUTTON]=1;
    PollInput();
    CHECK(ActionIsDown(ACT_MOVE_FWD) && ActionIsDown(ACT_THROW));
    CHECK(flares>0 && throwSelected==0 && throwCd<=0);
    Update(.01f);
    CHECK(isCharging && mouseCharge>0.f);

    /* Retry is a saved chapter re-entry, not a second cinematic. */
    currentState=STATE_GAMEOVER;gameWon=0;menuSelection=0;
    CanityKeyDown(VK_RETURN,0);
    CHECK(protocolRun.story==2 && currentLevel==2 && currentState==STATE_PLAYING &&
          !ProtocolCinematicActive());
    PollInput();
    CHECK(!ActionIsDown(ACT_MOVE_FWD) && !ActionIsDown(ACT_THROW));

    physical['W']=0;CanityKeyUp('W');
    currentState=STATE_GAMEOVER;gameWon=1;
    LoopQueueStart(START_NORMAL,0);StartGame();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    CHECK(protocolRun.story==0 && currentState==STATE_PLAYING && !ProtocolCinematicActive());
    PollInput();
    CHECK(!ActionIsDown(ACT_THROW) && !IsActionPressed(ACT_THROW));
    physical[VK_RBUTTON]=0;WindowProc(NULL,WM_RBUTTONUP,0,0);
    physical[VK_RBUTTON]=1;PollInput();
    CHECK(ActionIsDown(ACT_THROW) && IsActionPressed(ACT_THROW));
    Update(.01f);
    CHECK(isCharging && mouseCharge>0.f);
}

/* A quick tap can start and end entirely between two 120 Hz logic steps on
   a fast desktop. Exercise the real Win32 dispatch and poll/read/clear paths. */
static int pacedReads;
static void ReadPacedStep(void) {
    PollInput();
    if (IsActionPressed(ACT_MOVE_FWD)) ++pacedReads;
    UpdatePitch();
    Update((float)LOGIC_STEP);
}
static void TestSubtickTap(void) {
    double accum=0;
    memset(physical,0,sizeof physical);
    LoopClearInputEdges(); PollInput(); ClearKeyEdges();
    CHECK(currentState==STATE_PLAYING && !ProtocolCinematicActive());
    int vk=g_bindings[ACT_MOVE_FWD];
    CHECK(vk=='W');
    WindowProc(NULL,WM_KEYDOWN,(WPARAM)vk,0);
    WindowProc(NULL,WM_KEYUP,(WPARAM)vk,0);
    DesktopAdvanceLogic(&accum,0.002,LOGIC_STEP,ReadPacedStep,ClearKeyEdges);
    DesktopAdvanceLogic(&accum,0.002,LOGIC_STEP,ReadPacedStep,ClearKeyEdges);
    CHECK(!ActionIsDown(ACT_MOVE_FWD) && IsActionPressed(ACT_MOVE_FWD) && !pacedReads);
    DesktopAdvanceLogic(&accum,0.025,LOGIC_STEP,ReadPacedStep,ClearKeyEdges);
    CHECK(!IsActionPressed(ACT_MOVE_FWD) && pacedReads==1);
}

int main(void) {
    pGetState=FakePad;
    ProtocolBegin(1,0);
    currentState=STATE_PLAYING;
    Button(0);
    ProtocolCinematicStart();
    PressA();
    CHECK(!ProtocolCinematicActive() && currentState==STATE_PLAYING);
    protocolRun.story=2;protocolRun.role=2;
    ProtocolCinematicTransition(0);
    Button(0x1000);
    CHECK(ProtocolCinematicActive());
    PressA();
    CHECK(!ProtocolCinematicActive() && currentState==STATE_PLAYING);
    protocolRun.story=3;protocolRun.role=3;
    currentState=STATE_GAMEOVER;gameWon=1;
    protocolProfile=(ProtocolProfile){.briefSeen=1,.endings=PROTOCOL_STORY_COMPLETE};
    bankGold=610;
    SaveGame();
    CHECK(g_saveState==1 && ProtocolFreeRoleReward());
    ProtocolCinematicTransition(1);
    PressA();
    CHECK(!ProtocolCinematicActive() && currentState==STATE_GAMEOVER);
    Button(0x1000);
    CHECK(currentState==STATE_GAMEOVER);
    PressA();
    CHECK(currentState==STATE_MAIN_MENU && ProtocolFreeRoleReward());
    PressA();
    CHECK(ProtocolRoleUnlocked(1) && !ProtocolFreeRoleReward() && WalletBank()==610);
    LoadSettings();
    CHECK(ProtocolRoleUnlocked(1) && !ProtocolFreeRoleReward() && WalletBank()==610);
    TestPointerAndChapterHandoff();
    TestSubtickTap();
    printf("B-17 native input handoff: %d/%d checks\n",checks-failures,checks);
    return failures?1:0;
}
