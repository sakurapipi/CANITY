#include "environment_256.h"
#include "tactical_tools.h"
#include "entity.h"
#include "common.h"
#include "render.h"
#include "gamepad.h"
#include "loop_api.h"
#include "player_api.h"
#include "world_api.h"
#include "present_api.h"
#include "plat.h"
#include "calibration.h"
#include "protocol.h"
#include "shop.h"
#include "tutorial.h"

typedef struct { WORD wButtons; BYTE bLeftTrigger, bRightTrigger; SHORT sThumbLX, sThumbLY, sThumbRX, sThumbRY; } XGPAD;
typedef struct { DWORD dwPacketNumber; XGPAD Gamepad; } XGSTATE;

typedef DWORD(WINAPI* PFN_XInputGetState)(DWORD, XGSTATE*);

static PFN_XInputGetState pGetState = NULL;
static int gpTried = 0;
void GamepadInit(void) {
    if (gpTried) return;
    gpTried = 1;
    const char* dlls[4] = { "xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll", "xinput1_2.dll" };
    for (int i = 0; i < 4 && !pGetState; i++) {
        HMODULE h = LoadLibraryA(dlls[i]);
        if (!h) continue;
        FARPROC address=GetProcAddress(h,"XInputGetState");
        memcpy(&pGetState,&address,sizeof(pGetState));
    }
}

static int readPad(XGSTATE *state){
    if(!pGetState)GamepadInit();
    return pGetState && pGetState(0,state)==0;
}
#include "controller258.inc"
int GamepadWristDown(void){return PadPolicyWristDown();}
int GamepadActionDown(int act){return PadPolicyActionDown(act);}
int GamepadConnected(void){return PadPolicyConnected();}
void GamepadPoll(void){PadPolicyPoll();}
