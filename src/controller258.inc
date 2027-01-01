/* The native and browser backends map physical buttons to this one policy. */
#include "vertical258.h"
#include "airlock.h"
#include "station7.h"
#include "tactical_256.h"
#include "lockbox.h"
static int gpConnected = 0;
static int prevBtn = 0;
static unsigned char motion[ACT_COUNT];
static int wristButton;
static int PadPolicyWristDown(void){return wristButton;}
static int wasAvailable;
static double previousPoll;

static int PadPolicyActionDown(int act) {
    if(currentState!=STATE_PLAYING)return 0;
    return act>=0 && act<ACT_COUNT && motion[act]!=0;
}

/* Menu code consumes key-down dispatches, not gameplay's keyPressed[] buffer. */
static void GamepadMenuEdge(int edge) {
    static const struct { int mask; ActionId action; } button[] = {
        {0x2000,ACT_MENU_CANCEL},{0x1000,ACT_MENU_CONFIRM},
        {0x0001,ACT_MENU_UP},{0x0002,ACT_MENU_DOWN},
        {0x0004,ACT_MENU_LEFT},{0x0008,ACT_MENU_RIGHT}
    };
    if (currentState == STATE_SETTINGS && rebindingAct >= 0) {
        if (edge & 0x2000) CanityKeyDown(VK_BACK,0);
        return; /* Never bind a synthetic controller event as a keyboard key. */
    }
    for (unsigned i=0;i<sizeof(button)/sizeof(button[0]);i++) {
        if (edge & button[i].mask) {
            CanityGamepadMenuAction(button[i].action);
            break; /* One press batch must not act on a newly opened screen. */
        }
    }
}

static int PadPolicyConnected(void) { return gpConnected; }

/* 死区 0.25 */
static float deadzone(int v) {
    float f = (float)v / 32767.0f;
    if (f > -0.25f && f < 0.25f) return 0.0f;
    return f;
}

static void PadPolicyPoll(void) {
    double now=PlatNow();
    float dt=(float)fmax(0,fmin(.05,now-previousPoll));
    previousPoll=now;
    memset(motion,0,sizeof motion);wristButton=0;
    XGSTATE st;
    if (!readPad(&st)) {gpConnected=0;prevBtn=0;wasAvailable=0;return;}
    gpConnected = 1;
    XGPAD* g = &st.Gamepad;
    int packButtons=g->wButtons;
    int focused=PlatFocused();
    if(!focused || !wasAvailable){prevBtn=packButtons;wasAvailable=focused;return;}
    int packEdges=packButtons & ~prevBtn;
    if(calibActive){
        static const int buttons[]={0x4000,0x8000,0x1000,0x0200};
        if(packEdges&0x2000)CalibInputKey(VK_ESCAPE);
        else for(int lane=0;lane<4;lane++)if(packEdges&buttons[lane])CalibInputKey("QWER"[lane]);
        prevBtn=packButtons;
        return;
    }
    if(ProtocolCinematicActive() || (currentState==STATE_PLAYING && guideMode && tutorialDone)){
        GamepadMenuEdge(packEdges);
        prevBtn=packButtons;
        return;
    }
    if(ShopStationDetail() && (packEdges&0x0300)){
        if(packEdges&0x0200)ShopRefresh();
        else StationService7(1);
        prevBtn=packButtons;return;
    }
    if(currentState==STATE_SAFEHOUSE && (packEdges&0x0300)){
        if(packEdges&0x0100)ShopPrevPage();
        else ShopNextPage();
        prevBtn=packButtons;
        return;
    }
    if(currentState==STATE_PLAYING && isMapOpen && mapFullScreen){
        if(packEdges&(0x2000|0x0040|0x0010))CanityKeyDown(g_bindings[ACT_MAP],0);
        else if(packEdges&0x000c)VHMapSelect(packEdges&8?1:-1);
        prevBtn=packButtons;return;
    }
    if((packEdges&0x0020) && TacticalPadBackpack()){
        prevBtn=packButtons;
        return;
    }
    if(TacticalPanelOpen()){
        if(packEdges&0x0001)TacticalInputKey(VK_UP,0);
        if(packEdges&0x0002)TacticalInputKey(VK_DOWN,0);
        if(packEdges&0x0004)TacticalInputKey(VK_LEFT,0);
        if(packEdges&0x0008)TacticalInputKey(VK_RIGHT,0);
        if(packEdges&0x1000)TacticalInputKey(VK_RETURN,0);
        if(packEdges&0x2000)TacticalInputKey(VK_ESCAPE,0);
        if(packEdges&0x4000)TacticalInputKey(VK_SPACE,0);
        prevBtn=packButtons;return;
    }


    if(currentState!=STATE_PLAYING) {
        GamepadMenuEdge(packEdges);
        prevBtn=packButtons;
        return;
    }
    if (exitChoiceOpen) {
        /* The modal consumes one queued edge; horizontal and vertical input
           cycle the same two options. No gameplay input leaks through it. */
        if (packEdges&0x2000) keyPressed[VK_ESCAPE]=1;
        else if (packEdges&0x1000) keyPressed[VK_RETURN]=1;
        else if (packEdges&0x0005) keyPressed[VK_UP]=1;
        else if (packEdges&0x000a) keyPressed[VK_DOWN]=1;
        prevBtn=packButtons;
        return;
    }
    if(ShopStationActive() && !TacticalPanelOpen() && !lockActive && !Tact256WheelOpen()){
        if((packEdges&0x2000) && (AirP6ChargeFocused() || ShopStationPending(CounterRow()))){
            CounterReset();prevBtn=packButtons;return;
        }
        if(AirP6ChargeFocused() && (packEdges&0x000c)){
            CounterStepCharge(packEdges&4?-1:1);prevBtn=packButtons;return;
        }
        if(packEdges&0x0040){AirRequestShop();prevBtn=packButtons;return;}
    }
    if(!TacticalPanelOpen() && !lockActive && !air.phase && !shopOverlayOpen){
        if(packEdges&0x0040){
            CanityKeyDown(g_bindings[ACT_MAP],0);
            prevBtn=packButtons;return;
        }
        wristButton=!!(packButtons&0x0080);
    }
    /* Query controller movement as actions; rebinding a keyboard or mouse key
       cannot disconnect the stick, or erase a physically held keyboard key. */
    float lx=deadzone(g->sThumbLX),ly=deadzone(g->sThumbLY);
    if (ly>0.35f) motion[ACT_MOVE_FWD]=1;
    if (ly< -0.35f) motion[ACT_MOVE_BACK]=1;
    if (lx< -0.35f) motion[ACT_MOVE_LEFT]=1;
    if (lx>0.35f) motion[ACT_MOVE_RIGHT]=1;
    if(g->bLeftTrigger>100)motion[ACT_SPRINT]=1;
    if(packButtons&0x0100)motion[ACT_THROW]=1;
    if(packButtons&0x1000)motion[ACT_INTERACT]=1;
    if(packButtons&0x8000)motion[ACT_CRANK]=1;
    if(packButtons&0x4000)motion[ACT_CANCEL_CHARGE]=1;

    /* 转身：右摇杆直接改相机方向 */
    RenderAddPitchInput(deadzone(g->sThumbRY)*2.4f*dt/VOLUME_LOOK_RADIANS);
    float rx = deadzone(g->sThumbRX);
    if (rx != 0.0f) {
        float ang = rx * 3.3f * dt;
        if(hiddenIn>=0)ang=Env256HideYawDelta(hiddenIn,atan2f(dirY,dirX),ang);
        float c = cosf(ang), s2 = sinf(ang);
        float nx = dirX * c - dirY * s2;
        float ny = dirX * s2 + dirY * c;
        dirX = nx; dirY = ny;
        /* v2.2 修复：原来把 plane 长度写死 0.66，用手柄转一次身
           FOV 设置（95/105 度）就被重置回 66 度。只旋转，不重设长度。 */
        {
            float px = planeX * c - planeY * s2;
            float py = planeX * s2 + planeY * c;
            planeX = px; planeY = py;
        }
    }

    /* 按钮边缘 → 写 keyPressed（一次性动作走同一条通路） */
    int btn = g->wButtons;
    int edge = btn & ~prevBtn;
    if(edge&0x0010){CanityMenuAction();prevBtn=btn;return;}
    if(edge&0x2000){
        int key=g_bindings[ACT_FLASHLIGHT];
        if(key>0 && key<256)CanityKeyDown(key,0);
    }
    static const struct {int button;ActionId action;} edges[]={
        {0x1000,ACT_INTERACT},{0x4000,ACT_CANCEL_CHARGE},{0x0200,ACT_DODGE}
    };
    for(unsigned i=0;i<sizeof(edges)/sizeof(edges[0]);i++)if(edge&edges[i].button){
        int key=g_bindings[edges[i].action];
        if(key>0 && key<256)keyPressed[key]=1;
    }
    prevBtn = btn;
}
