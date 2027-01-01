/* Isolated native presentation & input probe: never uses a visible HWND. */
#include "common.h"
#include "game.h"
#include "state.h"
#include "loop_api.h"
#include "loop_private.h"
#include "ui.h"
#include "ui_menu.h"
#include "ui_archive.h"
#include "ui_theme.h"
#include "render.h"
#include "sprites.h"
#include "save.h"
#include "threat_tier.h"
#include "protocol.h"
#include "shop.h"
#include "help_book.h"
#include "lang.h"
#include "achievements.h"
#include "economy.h"

static int asserts,failures;
static unsigned palette[4]={0x79CDF2,0xA99AFF,0xF0C45A,0xF12B1C};
static const char *samples;
#define CHECK(x) do{++asserts;if(!(x)){++failures;fprintf(stderr,"%d: %s [state=%d tier=%d]\n",__LINE__,#x,currentState,UiThemeTier());}}while(0)

static void prefer(int risk){carryGold=bankGold=0;bankRiskPlan=risk;}
static void start(int mode){
    currentState=STATE_MAIN_MENU;
    if(mode==START_NORMAL){
        int tier=bankRiskPlan;
        LoopPrepareBankStart(mode,0);bankRiskPlan=tier;LoopConfirmBankEdit();
    }else{LoopQueueStart(mode,0);StartGame();}
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
}
static void frame(void){memset(pixels,0,(size_t)renderW*renderH*sizeof *pixels);RenderFrame();}
static unsigned color(int x,int y) {
    if(x<0 || y<0 || x>=renderW || y>=renderH)return 0;
    return pixels[(size_t)y*renderW+x]&0xffffffu;
}
static void dump(int tier,int language,const char *screen){
    if(!samples)return;
    char path[MAX_PATH*3];snprintf(path,sizeof path,"%s/%s-%d-%d.ppm",samples,screen,tier,language);
    FILE *f=fopen(path,"wb");CHECK(f!=NULL);if(!f)return;
    fprintf(f,"P6\n%d %d\n255\n",renderW,renderH);
    for(int y=0;y<renderH;y++)for(int x=0;x<renderW;x++){
        unsigned p=color(x,y);unsigned char rgb[]={p>>16,p>>8,p};
        fwrite(rgb,1,3,f);
    }
    fclose(f);
}
static void check_palette(int want){
    CHECK(UiThemeTier()==want);
    CHECK(UI_ACCENT==palette[want]);
}
static int themed_pixel(int x,int y,int want) {
    unsigned p=color(x,y);
    if(!p)return 0;
    /* The signature is a blended accent over the panel, not a different
       fixed ink. Compare by family chroma roughly to allow hot/idle alpha. */
    int r=(p>>16)&255,g=(p>>8)&255,b=p&255;
    if(want==0)return b>g && g>r+16;
    if(want==1)return b>r+16 && r>g+5;
    if(want==2)return r>g && g>b+15;
    return r>g+35 && r>b+35;
}
static void check_panel_pixel(int want) {
    MenuGeo g=GetMenuGeo();
    int x=g.panel.left+UIS(4)+UIS(9),y=g.panel.top+UIS(4);
    CHECK(themed_pixel(x,y,want));
    int badgeX=g.panel.right-UIS(4)-UIS(3)+1;
    CHECK(themed_pixel(badgeX,y,want));
    /* Last mark anchors a non-color distinction; adjacent pixels on the
       muted panel do not count as a mark. */
    if(g.panel.right-g.panel.left>=UIS(74)) {
        unsigned marker=color(badgeX,y);
        int last=badgeX-UIS(6)*want,after=last-UIS(6);
        CHECK(color(last,y)==marker && color(after,y)!=marker);
    }
}
static void practice(int risk,int mode,int language) {
    prefer(risk);LangSetPreference(language);
    currentState=STATE_MAIN_MENU;protocolProfile.briefSeen=1;
    check_palette(risk);
    frame();
    CHECK(color(renderW/2,0)==palette[risk]); /* Main has its own full-bleed rail. */
    if(mode==START_GUIDE)dump(risk,language,"home");
    start(mode);
    CHECK(currentState==STATE_PLAYING && trainingMode && (guideMode==(mode==START_GUIDE)));
    CHECK(CurrentRunThreatTier()==0 && !MonsterTierAtLeast(1));
    check_palette(risk);
    frame();
    PauseGame();
    CHECK(currentState==STATE_PAUSED);
    check_palette(risk);
    frame();
    check_panel_pixel(risk);
    RECT r=RowRect(GetMenuGeo(),0);
    int focused=0;
    for(int y=r.top;y<r.bottom;y++)for(int x=r.left+(r.right-r.left)/4;x<r.right-(r.right-r.left)/4;x++)
        if(color(x,y)==UI_EDGE_HOT)focused++;
    CHECK(focused>5); /* Selected label uses readable tier ink, not fixed green. */
    if(mode==START_GUIDE)dump(risk,language,"training-pause");
    menuSelection=1;ActivateMenuItem();
    CHECK(currentState==STATE_SETTINGS && prevState==STATE_PAUSED);
    check_palette(risk);
    frame();
    check_panel_pixel(risk);
    if(mode==START_GUIDE)dump(risk,language,"training-settings");
    /* A nested help/field-guide surface uses its source, not a stale run
       theme when opened from the front page. */
    currentState=STATE_HELP;prevState=STATE_PAUSED;
    check_palette(risk);
    currentState=STATE_BESTIARY;prevState=STATE_PAUSED;
    check_palette(risk);
    currentState=STATE_MAIN_MENU;
    CHECK(CurrentRunThreatTier()==0);
}
static void regular(void){
    prefer(2);LangSetPreference(LANG_EN);start(START_NORMAL);
    CHECK(currentState==STATE_PLAYING && CurrentRunThreatTier()==2);
    check_palette(2);
    SaveGame();
    CHECK(SaveHasPendingRun());
    prefer(0);
    PauseGame();check_palette(2);
    menuSelection=1;ActivateMenuItem();check_palette(2);
    currentState=STATE_HELP;prevState=STATE_PAUSED;check_palette(2);
    currentState=STATE_GAMEOVER;check_palette(2);
    currentState=STATE_MAIN_MENU;check_palette(0);
    CHECK(LoadSettings());
    prefer(0);
    ContinueRun();
    CHECK(currentState==STATE_PLAYING && CurrentRunThreatTier()==2);check_palette(2);
    currentState=STATE_SAFEHOUSE;shopPage=SHP_SHOP;check_palette(2);
    currentState=STATE_MAIN_MENU;
    prefer(1);StartDailyRun();
    if(LoopRunReplacementPending())LoopResolveRunReplacement(1);
    CHECK(currentState==STATE_PLAYING && dailyMode);
    int daily=CurrentRunThreatTier();PauseGame();check_palette(daily);
    currentState=STATE_MAIN_MENU;prefer(3);start(START_STORY);
    CHECK(currentState==STATE_MAIN_MENU && !protocolRun.story);
    if(ProtocolCinematicActive())CanityKeyDown(VK_ESCAPE,0);
    CHECK(!ProtocolCinematicActive());
    check_palette(PreviewThreatTier());
}
static void visual_audit(void){
    static const struct {GameState state;const char* name;} sample[]={
        {STATE_BANK,"bank"},{STATE_HUB,"skill-tree"},{STATE_HELP,"guide"},
        {STATE_BESTIARY,"field-guide"},{STATE_ACHIEVEMENTS,"achievements"},
        {STATE_SAFEHOUSE,"shop"},{STATE_GAMEOVER,"result"}
    };
    resIndex=6;InitPixels();SyncWindowSize();
    CHECK(renderW==2560 && renderH==1440);
    CHECK(!trainingMode && !guideMode);
    for(int lang=0;lang<2;lang++){
        unsigned signature[sizeof sample/sizeof *sample]={0};
        LangSetPreference(lang);
        for(unsigned i=0;i<sizeof sample/sizeof *sample;i++){
            currentState=sample[i].state;
            prevState=STATE_MAIN_MENU;shopPage=SHP_SHOP;
            if(currentState==STATE_BANK)LoopBeginBankEdit();
            if(currentState==STATE_BESTIARY)UiArchiveOpen();
            frame();
            unsigned hash=2166136261u;
            for(int q=0;q<renderW*renderH;q+=29)hash=(hash^pixels[q])*16777619u;
            for(unsigned j=0;j<i;j++)CHECK(hash!=signature[j]);
            signature[i]=hash;
            dump(UiThemeTier(),lang,sample[i].name);
        }
    }
}
int main(int argc,char **argv){
    samples=argc>1?argv[1]:NULL;
    srand(252);resIndex=0;InitPixels();SyncWindowSize();SpritesInit();InitAchievements();
    CHECK(renderW==800 && renderH==600 && pixels && SpritesReady());
    for(int lang=LANG_EN;lang<=LANG_ZH;lang++)for(int i=0;i<4;i++){
        practice(i,START_TRAINING,lang);practice(i,START_GUIDE,lang);
    }
    regular();
    if(samples)visual_audit();
    printf("Native four-tier display: %d/%d (actual Training, Guide, Classic/Continue, Daily, retired story gate; both locales)\n",asserts-failures,asserts);
    return failures!=0;
}
