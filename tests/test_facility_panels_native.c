/* Windows offscreen UI route acceptance; no real window, cursor, capture, audio or profile. */
#include "common.h"
#include "game.h"
#include "run_rewards.h"
#include "ui_pages.h"
#include "state.h"
#include "loop_api.h"
#include "loop_private.h"
#include "world_api.h"
#include "player_api.h"
#include "present_api.h"
#include "plat.h"
#include "render.h"
#include "sprites.h"
#include "core_rng.h"
#include "ui.h"
#include "ui_menu.h"
#include "ui_archive.h"
#include "ui_field_style.h"
#include "../src/domain/ui/ui_overlay.h"
#include "shop.h"
#include "lockbox.h"
#include "lang.h"
#include <inttypes.h>

#define CHECK(e) do{if(!(e)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#e);return 2;}}while(0)
void __wrap_PlatShowCursor(int v){(void)v;}
void __wrap_PlatSetCapture(int v){(void)v;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
static void downup(int key){CanityKeyDown(key,0);CanityKeyUp(key);}
static uint64_t paint(const char* name,void (*draw)(void),int image){
    size_t n=(size_t)renderW*renderH;
    for(size_t i=0;i<n;i++)pixels[i]=0x111B21;
    draw();
    uint64_t hash=UINT64_C(14695981039346656037);unsigned changed=0;
    for(size_t i=0;i<n;i++){hash=(hash^pixels[i])*UINT64_C(1099511628211);changed+=pixels[i]!=0x111B21;}
    if(changed<30){fprintf(stderr,"No visible %s panel\n",name);exit(3);}
    if(image && getenv("CANITY_PANEL_DUMP")){
        char file[120];snprintf(file,sizeof file,"%s.ppm",name);
        FILE *f=fopen(file,"wb");if(!f)exit(4);
        fprintf(f,"P6\n%d %d\n255\n",renderW,renderH);
        for(size_t i=0;i<n;++i){unsigned c=pixels[i];fputc((c>>16)&255,f);fputc((c>>8)&255,f);fputc(c&255,f);}
        fclose(f);
    }
    printf("%s %016" PRIx64 " %u\n",name,hash,changed);return hash;
}
int main(int argc,char **argv){
    CHECK(argc==4 && !g_hwnd && getenv("CANITY_DATA_DIR") && strstr(getenv("CANITY_DATA_DIR"),"facility-panels-"));
    int gpu=atoi(argv[1]),lang=atoi(argv[2]);resIndex=atoi(argv[3]);
    winW=resolutions[resIndex][0];winH=resolutions[resIndex][1];renderScaleIndex=0;
    rng_world_seed(253);RunRngSeed(253);PlatPresentLoadPreference();
    CHECK(PlatPresentMode()==(gpu?PRESENT_GPU_COMBINE:PRESENT_CPU_ONLY));
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();LoopQueueStart(START_NORMAL,0);StartGame();
    CHECK(currentState==STATE_PLAYING && pixels);g_lang=lang;
    for(int i=0;i<80;i++){Render3D();if(!gpu||UiFieldCombine())break;Sleep(8);}
    printf("%dx%d route=%d disp=%d language=%d\n",winW,winH,PlatGpuWallRoute(),PlatGpuWallDisposition(),g_lang);
    CHECK(UiFieldCombine()==gpu);
    downup(VK_ESCAPE);CHECK(currentState==STATE_PAUSED);
    paint("pause",UiDrawMenuPages,0);
    RECT back=RowRect(GetMenuGeo(),0);CanityMouseClick((back.left+back.right)/2,(back.top+back.bottom)/2);
    CHECK(currentState==STATE_PLAYING);
    hiddenIn=0;downup('T');CHECK(currentState==STATE_SAFEHOUSE && shopPage==SHP_SHOP);
    paint("supplies",UiDrawMenuPages,1);
    int x0,y0,x1,y1;PageTabRect(2,&x0,&y0,&x1,&y1);
    CanityMouseClick((x0+x1)/2,(y0+y1)/2);CHECK(shopPage==SHP_REST);
    paint("rest",UiDrawMenuPages,0);ShopLeave();
    CHECK(currentState==STATE_PLAYING);
    currentState=STATE_MAIN_MENU;menuSelection=0;paint("entry",UiDrawMenuPages,1);
    currentState=STATE_SETTINGS;settingsPopupOpen=0;paint("settings",UiDrawMenuPages,0);
    currentState=STATE_HUB;paint("skills",UiDrawMenuPages,0);
    currentState=STATE_BANK;paint("bank",UiDrawMenuPages,0);
    currentState=STATE_ACHIEVEMENTS;paint("achievements",UiDrawMenuPages,0);
    UiArchiveOpen();currentState=STATE_BESTIARY;UiArchiveSetTab(0);UiArchiveSelect(0);paint("codex",UiDrawMenuPages,1);
    UiArchiveSetTab(1);paint("rooms",UiDrawMenuPages,0);UiArchiveSetTab(2);paint("events",UiDrawMenuPages,0);
    currentState=STATE_PLAYING;paint("calibration",UiDrawCalibration,0);
    exitChoiceOpen=1;exitChoiceConfirm=0;uint64_t first=paint("extract",UiDrawExitChoice,1);
    exitChoiceConfirm=1;CHECK(first!=paint("confirm",UiDrawExitChoice,0));exitChoiceOpen=exitChoiceConfirm=0;
    currentState=STATE_HELP;paint("help",UiDrawMenuPages,0);currentState=STATE_PLAYING;
    containerCount=1;containers[0].active=1;
    for(int i=0;i<LOCK_TYPE_COUNT;i++){char tag[16];snprintf(tag,sizeof tag,"lock%d",i);
        containers[0].locked=1;containers[0].lockType=i;LockOpenFor(0,i);CHECK(lockActive);paint(tag,DrawLockOverlay,i==3);CloseLockOverlay();}
    CHECK(!g_hwnd);ShutdownWorkers();return 0;
}
