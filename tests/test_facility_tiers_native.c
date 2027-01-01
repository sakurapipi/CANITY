/* Both native render routes, including a genuinely re-opened, isolated save. */
#include "common.h"
#include "game.h"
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
#include "ui_field_style.h"
#include "ui_archive.h"
#include "lang.h"
#include "save.h"
#include "economy.h"
#include "protocol.h"
#include "threat_tier.h"

static const unsigned history[4]={0x79CDF2,0xA99AFF,0xF0C45A,0xF12B1C};
#define REQUIRE(e) do{if(!(e)){fprintf(stderr,"FAIL line %d: %s; expected state %d; real tier %d, real mode %d/%d\n",__LINE__,#e,currentState,UiThemeTier(),PlatGpuWallRoute(),PlatGpuWallDisposition());return 2;}}while(0)
void __wrap_PlatShowCursor(int x){(void)x;}
void __wrap_PlatSetCapture(int x){(void)x;}
void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}
static void activate_route(int gpu){
    for(int i=0;i<100;i++){Render3D();if(!gpu||UiFieldCombine())break;Sleep(8);}
}
static unsigned long long panel(const char* name,int tier,int dump){
    memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);
    UiDrawMenuPages();
    unsigned long long h=14695981039346656037ULL;
    for(int y=renderH/12;y<renderH*11/12;y+=3)for(int x=renderW/20;x<renderW*19/20;x+=3)
        h=(h^pixels[(size_t)y*renderW+x])*1099511628211ULL;
    if(dump && getenv("CANITY_PANEL_DUMP")){
        char file[100];snprintf(file,sizeof file,"%s-tier%d.ppm",name,tier+1);
        FILE* f=fopen(file,"wb");if(!f)exit(4);
        fprintf(f,"P6\n%d %d\n255\n",renderW,renderH);
        for(int i=0;i<renderW*renderH;i++){unsigned c=pixels[i];fputc(c>>16&255,f);fputc(c>>8&255,f);fputc(c&255,f);}
        fclose(f);
    }
    printf("%s %d %016llx\n",name,tier+1,h);return h;
}
int main(int argc,char **argv){
    REQUIRE(argc==4 && getenv("CANITY_DATA_DIR") && strstr(getenv("CANITY_DATA_DIR"),"facility-tiers-"));
    int gpu=atoi(argv[1]),zh=atoi(argv[2]),cold=!strcmp(argv[3],"cold");
    if(cold){hasSave=LoadSettings();REQUIRE(hasSave);}
    resIndex=2;winW=1280;winH=720;renderScaleIndex=0;g_lang=zh;
    rng_world_seed(253);RunRngSeed(253);PlatPresentLoadPreference();
    InitPixels();SpritesInit();BuildShadeTables();InitWorkers();
    if(cold){
        menuSelection=0;currentState=STATE_MAIN_MENU;
        REQUIRE(SaveHasPendingRun() && SavePendingThreatTier()==3 && MainMenuContinueFocused());
        bankRiskPlan=0;bankGold=0;carryGold=0;
        REQUIRE(PreviewThreatTier()==0 && UiFieldAccent()==history[3]);
        panel("cold-home-continue",3,0);
        REQUIRE((pixels[renderW/2]&0xffffffu)==history[0]); /* independent next-run rail */
        ContinueRun();REQUIRE(currentState==STATE_PLAYING && CurrentRunThreatTier()==3);
        activate_route(gpu);REQUIRE(UiFieldCombine()==gpu && UiThemeTier()==3);
        ShutdownWorkers();printf("PASS cold restore: %s %s\n",zh?"ZH":"EN",gpu?"combine":"cpu");return 0;
    }
    currentState=STATE_MAIN_MENU;protocolProfile.briefSeen=1;menuSelection=0;
    REQUIRE(!SaveHasPendingRun());bankRiskPlan=0;bankGold=carryGold=0;
    LoopQueueStart(START_NORMAL,0);StartGame();
    REQUIRE(currentState==STATE_PLAYING);activate_route(gpu);REQUIRE(UiFieldCombine()==gpu);
    unsigned long long hashes[4][3]={{0}};
    for(int t=0;t<4;t++){
        /* A contract sets a floor minimum. Also re-enter the renderer with
           each committed tier rather than setting a mock colour or route. */
        currentState=STATE_PLAYING;bankRiskPlan=t;bankGold=carryGold=0;
        ThreatTierConfirmPlan();CommitThreatTierForFloor(currentLevel);
        REQUIRE(CurrentRunThreatTier()==t && UiFieldAccent()==history[t]);
        prevState=STATE_PLAYING;currentState=STATE_PAUSED;
        hashes[t][0]=panel("pause",t,1);
        currentState=STATE_BESTIARY;prevState=STATE_PAUSED;UiArchiveOpen();
        REQUIRE(UiThemeTier()==t);hashes[t][1]=panel("archive",t,0);
        currentState=STATE_MAIN_MENU;menuSelection=0;
        REQUIRE(PreviewThreatTier()==t && UiThemeTier()==t);
        hashes[t][2]=panel("home",t,1);REQUIRE((pixels[renderW/2]&0xffffffu)==history[t]);
        for(int old=0;old<t;old++)for(int k=0;k<3;k++)REQUIRE(hashes[old][k]!=hashes[t][k]);
    }
    /* A normal floor commit, without rearranging the contract, increases the
       actual tier when carried gold increases. Menus must follow that commit. */
    currentState=STATE_PLAYING;bankGold=carryGold=bankRiskPlan=0;
    ThreatTierConfirmPlan();CommitThreatTierForFloor(currentLevel);REQUIRE(UiThemeTier()==0);
    carryGold=100000;CommitThreatTierForFloor(currentLevel);REQUIRE(UiThemeTier()==3);
    PauseGame();REQUIRE(currentState==STATE_PAUSED);
    menuSelection=2;ActivateMenuItem();
    REQUIRE(currentState==STATE_MAIN_MENU && SaveHasPendingRun() && SavePendingThreatTier()==3);
    bankGold=carryGold=bankRiskPlan=0;
    printf("pending %d visible %d entered %d selection %d actual %d\n",SaveHasPendingRun(),hasSave,protocolProfile.briefSeen,menuSelection,SavePendingThreatTier());
    REQUIRE(MainMenuContinueFocused() && UiThemeTier()==0 && SavePendingThreatTier()==3);
    menuSelection=1;REQUIRE(!MainMenuContinueFocused() && UiThemeTier()==0);
    REQUIRE(!g_hwnd);ShutdownWorkers();
    printf("PASS historical palette, live escalation and saved Continue: %s %s\n",zh?"ZH":"EN",gpu?"combine":"cpu");
    return 0;
}
