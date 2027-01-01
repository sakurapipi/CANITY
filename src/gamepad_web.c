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

#include <emscripten.h>
typedef struct { int wButtons,bLeftTrigger,sThumbLX,sThumbLY,sThumbRX,sThumbRY; } XGPAD;
typedef struct { XGPAD Gamepad; } XGSTATE;
EM_JS(int, browserPad258,(int *out),{
    if(!navigator.getGamepads)return 0;
    var list;
    try {list=navigator.getGamepads();} catch(e){return 0;}
    for(var i=0;i<list.length;i++){
        var pad=list[i];
        if(!pad || pad.mapping!=="standard" || pad.buttons.length<16 || pad.axes.length<4)continue;
        var masks=[4096,8192,16384,32768,256,512,0,0,32,16,64,128,1,2,4,8];
        var b=0,ptr=out>>2;
        for(var k=0;k<16;k++)if(pad.buttons[k].pressed)b|=masks[k];
        HEAP32[ptr]=b;
        HEAP32[ptr+1]=(pad.buttons[6].value*255)|0;
        for(var a=0;a<4;a++)HEAP32[ptr+2+a]=(pad.axes[a]*(a%2?-32767:32767))|0;
        return 1;
    }
    return 0;
});
static int readPad(XGSTATE *state){
    int data[6];
    if(!browserPad258(data))return 0;
    state->Gamepad=(XGPAD){data[0],data[1],data[2],data[3],data[4],data[5]};
    return 1;
}
#include "controller258.inc"
void GamepadInit(void){
    gpConnected=prevBtn=wasAvailable=wristButton=0;
    memset(motion,0,sizeof motion);
    previousPoll=PlatNow();
}
int GamepadWristDown(void){return PadPolicyWristDown();}
int GamepadActionDown(int act){return PadPolicyActionDown(act);}
int GamepadConnected(void){return PadPolicyConnected();}
void GamepadPoll(void){PadPolicyPoll();}
