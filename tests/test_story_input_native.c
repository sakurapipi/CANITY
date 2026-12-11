#include "game.h"
#include "state.h"
#include "loop_api.h"
#include "present_api.h"
#include "protocol.h"
#include "ui.h"
#include "save.h"
#include "wallet.h"
#include <stdio.h>
/* Production Win32 input backend; substitute only XInput/focus in this test. */
#include "../src/gamepad.c"

static XGSTATE sample;
static int checks,failures;
static DWORD WINAPI FakePad(DWORD index,XGSTATE *state) {
    (void)index;
    *state=sample;
    return 0;
}
int __wrap_PlatFocused(void){return 1;}
void __wrap_PlatShowCursor(int visible){(void)visible;}
#define CHECK(e) do { checks++; if(!(e)){failures++;fprintf(stderr,"FAIL %d: %s\n",__LINE__,#e);} } while(0)
static void Button(WORD value) {sample.Gamepad.wButtons=value;GamepadPoll();}
static void PressA(void) {Button(0);Button(0x1000);}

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
    printf("B-17 native controller: %d/%d checks\n",checks-failures,checks);
    return failures?1:0;
}

