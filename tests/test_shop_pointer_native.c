#include "common.h"
#include "game.h"
#include "loop_api.h"
#include "loop_private.h"
#include "plat.h"
#include "present_api.h"
#include "protocol.h"
#include "render.h"
#include "shop.h"
#include "airlock_p6.h"
#include "vertical258.h"
#include "state.h"
#include "ui.h"
#include "ui_menu.h"
#include "ui_theme.h"
#include <stdio.h>

static int checks,failed,cursorVisible=1,cursorCalls,watchFrame,hotFrames,clientWidth,clientHeight;
static RECT hovered;
#define CHECK(e) do{++checks;if(!(e)){++failed;fprintf(stderr,"line %d: %s\n",__LINE__,#e);}}while(0)
int __wrap_PlatFocused(void){return 1;}
int __wrap_PlatKeyDown(int k){(void)k;return 0;}
void __wrap_PlatShowCursor(int visible){cursorVisible=visible;++cursorCalls;}
void __wrap_PlatCenterCursor(void){}
void __wrap_PlatSetCapture(int on){(void)on;}
void __wrap_PlatWindowSize(int*w,int*h){if(w)*w=clientWidth;if(h)*h=clientHeight;}
unsigned *__wrap_PlatAcquireTarget(int w,int h){static unsigned pixels[3840*1440];(void)w;(void)h;return pixels;}
void __real_FrameRectWin(int x0,int y0,int x1,int y1,unsigned color,float alpha,int thick);
void __wrap_FrameRectWin(int x0,int y0,int x1,int y1,unsigned color,float alpha,int thick){
    if(watchFrame && x0==hovered.left && x1==hovered.right && y0==hovered.top && y1==hovered.bottom &&
       color==UI_INFO && thick==2)++hotFrames;
    __real_FrameRectWin(x0,y0,x1,y1,color,alpha,thick);
}

/* Client pixel that maps exactly to a chosen logical pixel inside the canvas. */
static int to_client_x(PlatPresentRect r,int x){return r.dx+(x*r.dw+winW-1)/winW;}
static int to_client_y(PlatPresentRect r,int y){return r.dy+(y*r.dh+winH-1)/winH;}
static void pointer(PlatPresentRect r,UINT message,int x,int y){
    WindowProc(NULL,message,message==WM_LBUTTONDOWN?MK_LBUTTON:0,
               MAKELPARAM(to_client_x(r,x),to_client_y(r,y)));
}
static void release_tab(void){WindowProc(NULL,WM_KEYUP,VK_TAB,0);}
static void configure(int width,int height,int scale){
    clientWidth=width;clientHeight=height;renderScaleIndex=scale;
    InitPixels();SyncWindowSize();
}
static void pause_checks(void){
    currentState=STATE_PAUSED;menuSelection=1;cursorVisible=1;
    PlatPresentRect p=PresentRectForClient(clientWidth,clientHeight);
    RECT r=RowRect(GetMenuGeo(),0);
    int x=(r.left+r.right)/2,y=(r.top+r.bottom)/2;
    pointer(p,WM_MOUSEMOVE,x,y);CHECK(menuSelection==0 && g_mousePos.x==x && g_mousePos.y==y);
    int before=cursorCalls;release_tab();CHECK(cursorCalls==before && cursorVisible==1);
    menuSelection=1;
    pointer(p,WM_LBUTTONDOWN,r.right,y);
    CHECK(currentState==STATE_PAUSED && menuSelection==1);
    currentState=STATE_PAUSED;menuSelection=0;
    pointer(p,WM_LBUTTONDOWN,x,r.bottom);
    CHECK(currentState==STATE_PAUSED && menuSelection==0);
}
static void shop_checks(void){
    currentState=STATE_PLAYING;hiddenIn=0;
    StorySave258 retained=VerticalCapture(1,posX,posY);retained.generation=3;VerticalRestore(retained);AirP6Restore(NULL);
    CanityKeyDown(g_bindings[ACT_UPGRADE],0);CanityKeyUp(g_bindings[ACT_UPGRADE]);
    CHECK(currentState==STATE_SAFEHOUSE && cursorVisible==1 && shopPage==SHP_SHOP);
    PlatPresentRect p=PresentRectForClient(clientWidth,clientHeight);
    int before=cursorCalls;
    CanityKeyDown(VK_TAB,0);release_tab();
    CHECK(cursorVisible==1 && cursorCalls==before);
    CHECK(shopPage==SHP_TREE);
    int left,top,right,bottom;
    PageTabRect(2,&left,&top,&right,&bottom);
    int x=(left+right)/2,y=(top+bottom)/2;
    pointer(p,WM_MOUSEMOVE,x,y);
    CHECK(g_mousePos.x==x && g_mousePos.y==y && safehouseHoverTab==2);
    pointer(p,WM_LBUTTONDOWN,x,y);
    CHECK(shopPage==SHP_REST);
    shopRow=0;
    SafehouseCardRect(1,&hovered);
    x=(hovered.left+hovered.right)/2;y=(hovered.top+hovered.bottom)/2;
    pointer(p,WM_MOUSEMOVE,x,y);
    CHECK(g_mousePos.x==x && g_mousePos.y==y && safehouseHoverRow==1 && shopRow==0);
    watchFrame=1;hotFrames=0;UiDrawMenuPages();watchFrame=0;
    CHECK(hotFrames==1); /* Not just the hover variable: the real card must paint. */
    pointer(p,WM_MOUSEMOVE,hovered.right,y);
    CHECK(safehouseHoverRow==-1);
    pointer(p,WM_LBUTTONDOWN,hovered.right,y);
    CHECK(shopRow==0);
    if(p.dx>0){
        WindowProc(NULL,WM_MOUSEMOVE,0,MAKELPARAM(p.dx-1,to_client_y(p,y)));
        CHECK(g_mousePos.x==-1 && safehouseHoverRow==-1);
    }
    pointer(p,WM_MOUSEMOVE,x,y);
    WindowProc(NULL,WM_MOUSELEAVE,0,0);
    CHECK(safehouseHoverRow==-1 && safehouseHoverTab==-1);
    ShopLeave();
    CHECK(currentState==STATE_PLAYING && cursorVisible==0 && firstMouseMove);
}
int main(void){
    configure(1280,720,0);
    LoopQueueStart(START_NORMAL,0);StartGame();
    CHECK(currentState==STATE_PLAYING);
    /* Start opened a fresh isolated slot; Win32 messages are dispatched without a visible HWND. */
    resIndex=2; /* Explicit 1280x720 rendered on a larger client. */
    configure(1920,1080,2);CHECK(renderW==1280 && renderH==720);pause_checks();shop_checks();
    configure(3840,960,3);
    PlatPresentRect wide=PresentRectForClient(clientWidth,clientHeight);
    CHECK(wide.dx>0);pause_checks();shop_checks();
    ProtocolBegin(1,0);
    currentState=STATE_PLAYING;
    ProtocolCinematicStart();
    CHECK(ProtocolCinematicActive());
    CanityKeyDown(VK_RETURN,0);CanityKeyUp(VK_RETURN);
    CHECK(!ProtocolCinematicActive());
    ProtocolCinematicTransition(0);
    CHECK(ProtocolCinematicActive());
    CanityKeyDown(VK_RETURN,0);CanityKeyUp(VK_RETURN);
    CHECK(!ProtocolCinematicActive());
    shop_checks();
    printf("Windows native shop pointer: %d/%d checks\n",checks-failed,checks);
    return failed?1:0;
}
